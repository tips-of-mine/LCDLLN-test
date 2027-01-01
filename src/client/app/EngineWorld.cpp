// Engine — monde ouvert (chantier « Royaumes ») : décor et bâtiments INSTANCIÉS.
//
// Le rendu historique des props (BuildPropFromMesh / BuildPropFromMeshMatrix)
// cuit chaque instance dans ses propres buffers GPU et ouvre une passe par prop :
// viable pour quelques centaines d'objets, pas pour un continent (≈130 000
// éléments de décor + des dizaines de milliers de pièces de bâtiments). Ici :
//   - UN mesh GPU par chemin de mesh (partagé par toutes ses instances) ;
//   - des matrices d'instance écrites chaque frame dans un anneau de buffers
//     HOST_VISIBLE (un slot par frame en vol) ;
//   - UN GeometryPass::RecordInstanced par frame (une passe, un draw par lot
//     mesh × matériau × niveau de fondu).
// Les instances sont rangées dans engine::world::scatter::ScatterField (grille
// XZ) : seules les cases proches sont visitées, puis filtrage distance + frustum.

#include "src/client/app/Engine.h"
#include "src/client/world/ServiceSigns.h"

#include "src/client/render/DeferredPipeline.h"
#include "src/client/render/InstanceBatch.h"
#include "src/client/render/ClothWind.h"
#include "src/client/render/static_mesh/StaticMeshLoader.h"
#include "src/shared/world/instances/ScatterInstances.h"
#include "src/client/world/scatter/PropMaterialRules.h"
#include "src/shared/core/Log.h"
#include "src/shared/core/ProfilerSummary.h"
#include "src/shared/platform/FileSystem.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace engine
{
	bool Engine::EnsureScatterMesh(uint32_t meshId)
	{
		if (meshId >= m_scatterMeshes.size())
			m_scatterMeshes.resize(static_cast<size_t>(meshId) + 1u);
		ScatterMeshGpu& entry = m_scatterMeshes[meshId];
		if (entry.attempted) return entry.valid;
		entry.attempted = true;
		if (!m_pipeline) return false;
		if (!m_pipeline->GetMaterialDescriptorCache().IsValid()) return false;

		const std::string& meshPath = m_scatterField.MeshPaths()[meshId];
		// Monde « Royaumes » : un mesh nouveau peut arriver en cours de partie ; ses
		// matériaux réécrivent le set bindless partagé, que la frame précédente ne doit
		// plus lire. Rare (une fois par modèle) : attente du GPU.
		if (m_cellWorld && m_vkDeviceContext.IsValid())
			vkDeviceWaitIdle(m_vkDeviceContext.GetDevice());
		if (!LoadScatterParts(meshPath, entry.parts, &entry.localMin, &entry.localMax))
		{
			LOG_WARN(Render, "[Scatter] mesh introuvable ou vide '{}' (instances ignorees)", meshPath);
			return false;
		}
		entry.serviceKey = engine::client::ServiceKeyFromMeshPath(meshPath);
		// Niveaux de détail optionnels (atelier décors) : <base>_LOD1/_LOD2/_BB.gltf à
		// côté du mesh. Absents pour les meshes historiques -> comportement inchangé.
		const std::string contentRoot = m_cfg.GetString("paths.content", "game/data");
		const auto dot = meshPath.find_last_of('.');
		const std::string stem = dot == std::string::npos ? meshPath : meshPath.substr(0, dot);
		const char* kSuffix[3] = { "_LOD1.gltf", "_LOD2.gltf", "_BB.gltf" };
		for (int l = 0; l < 3; ++l)
		{
			const std::string lodPath = stem + kSuffix[l];
			if (engine::platform::FileSystem::Exists(contentRoot + "/" + lodPath))
				LoadScatterParts(lodPath, entry.lodParts[l], nullptr, nullptr);
		}
		entry.valid = !entry.parts.empty();
		return entry.valid;
	}

	const std::vector<Engine::PropPart>& Engine::ScatterPartsForDistance(const ScatterMeshGpu& mesh, float distM) const
	{
		// Seuils propres au décor instancié (config world.scatter.lod1_m / lod2_m /
		// billboard_m, défauts 30 / 70 / 110 m) : le billboard doit apparaître avant
		// la distance de culling des grands objets (cull_large_m, 150 m). Niveau
		// absent -> niveau plus détaillé disponible (meshes historiques : LOD0 seul).
		const float d1 = m_scatterLodM[0], d2 = m_scatterLodM[1], d3 = m_scatterLodM[2];
		int level = 0;
		if (distM > d3) level = 3;
		else if (distM > d2) level = 2;
		else if (distM > d1) level = 1;
		for (int l = level; l >= 1; --l)
			if (!mesh.lodParts[l - 1].empty())
				return mesh.lodParts[l - 1];
		return mesh.parts;
	}

	bool Engine::LoadScatterParts(const std::string& meshPath, std::vector<PropPart>& out,
		engine::math::Vec3* outMin, engine::math::Vec3* outMax)
	{
		const std::string contentRoot = m_cfg.GetString("paths.content", "game/data");
		auto& materialCache = m_pipeline->GetMaterialDescriptorCache();
		auto cpu = engine::render::staticmesh::StaticMeshLoader::LoadCpuOnlyForTests(contentRoot + "/" + meshPath);
		if (!cpu || cpu->vertices.empty() || cpu->submeshes.empty())
			return false;
		// AABB locale (bornes de culling + empreinte de collision).
		if (outMin != nullptr && outMax != nullptr)
		{
			*outMin = { 1e30f, 1e30f, 1e30f };
			*outMax = { -1e30f, -1e30f, -1e30f };
			for (const auto& v : cpu->vertices)
			{
				*outMin = { std::min(outMin->x, v.pos[0]), std::min(outMin->y, v.pos[1]), std::min(outMin->z, v.pos[2]) };
				*outMax = { std::max(outMax->x, v.pos[0]), std::max(outMax->y, v.pos[1]), std::max(outMax->z, v.pos[2]) };
			}
		}
		std::string meshDir;
		{
			const auto slash = meshPath.find_last_of('/');
			if (slash != std::string::npos) meshDir = meshPath.substr(0, slash + 1);
		}
		// Regroupe les indices par matériau (une partie GPU par matériau), ordre
		// d'apparition des sous-maillages (déterministe).
		std::vector<std::string> matOrder;
		std::unordered_map<std::string, std::vector<uint32_t>> idxByMat;
		std::unordered_map<std::string, const engine::render::staticmesh::StaticSubMesh*> repByMat;
		for (const auto& sub : cpu->submeshes)
		{
			auto [it, inserted] = idxByMat.try_emplace(sub.materialName);
			if (inserted) { matOrder.push_back(sub.materialName); repByMat[sub.materialName] = &sub; }
			it->second.insert(it->second.end(), cpu->indices.begin() + sub.firstIndex,
				cpu->indices.begin() + sub.firstIndex + sub.indexCount);
		}

		// Politique de matériaux (cf. PropMaterialRules.h) : textures glTF si
		// présentes ; sinon textures du kit pour les matériaux « MI_* » ; sinon
		// couleur de sommet (décor nature). Cache par (matériau, texture).
		auto resolveMaterial = [&](const std::string& matName,
			const engine::render::staticmesh::StaticSubMesh* rep) -> uint32_t
		{
			const std::string key = matName + "|" + (rep ? rep->baseColorUri : std::string()) + "|" + meshDir;
			if (auto c = m_scatterMatCache.find(key); c != m_scatterMatCache.end()) return c->second;
			uint32_t idx = materialCache.GetDefaultMaterialIndex();
			engine::render::Material mat{};
			if (rep && !rep->baseColorUri.empty())
			{
				const engine::render::TextureHandle bc = m_assetRegistry.LoadTexture(meshDir + rep->baseColorUri, /*useSrgb*/ true);
				if (bc.IsValid())
				{
					mat.baseColor = bc;
					if (!rep->normalUri.empty())
						if (auto n = m_assetRegistry.LoadTexture(meshDir + rep->normalUri, false); n.IsValid()) mat.normal = n;
					if (!rep->ormUri.empty())
						if (auto o = m_assetRegistry.LoadTexture(meshDir + rep->ormUri, false); o.IsValid()) mat.orm = o;
					if (rep->alphaCutout) mat.flags = engine::render::MaterialFlags::AlphaCutout;
					// v1.0.141 — cristaux et brume de l'Oracle : matériau émissif (opaque).
					if (rep->emissive > 0.0f && !rep->alphaCutout)
					{
						mat.flags = engine::render::MaterialFlags::Emissive;
						mat.emissive = rep->emissive;
					}
					// 05/12/2026 — matériau transmissif (KHR_materials_transmission) : dessiné par
					// TransmissivePass au lieu du GBuffer, seulement si la passe est prête (sinon
					// il reste opaque, comme avant).
					// Playtest 18/12/2026 — eau calme (« MI_*Water_Still* ») : dessinée en eau
					// transparente par TransmissivePass (bit StillWater) au lieu d'une surface opaque
					// très lisse qui reflétait le ciel en blanc (« eau gelée » des fontaines).
					const bool stillWater = matName.find("Water_Still") != std::string::npos && !rep->alphaCutout;
					const bool transmissive = (rep->transmission > 0.0f || stillWater) && !rep->alphaCutout && m_transmissivePass.IsValid();
					if (transmissive)
					{
						mat.flags = static_cast<engine::render::MaterialFlags>(
							static_cast<uint32_t>(mat.flags) | static_cast<uint32_t>(engine::render::MaterialFlags::Transmissive));
						mat.transmission = rep->transmission > 0.0f ? rep->transmission : 0.9f;
						if (stillWater)
							mat.flags = static_cast<engine::render::MaterialFlags>(
								static_cast<uint32_t>(mat.flags) | static_cast<uint32_t>(engine::render::MaterialFlags::StillWater));
						// Playtest 17/12/2026 — fumées et brumes (« MI_*Mist* », ex. fumée du puits de
						// l'Oracle) : volume doux au lieu d'une surface de verre (cf. transmissive.frag).
						if (matName.find("Mist") != std::string::npos)
							mat.flags = static_cast<engine::render::MaterialFlags>(
								static_cast<uint32_t>(mat.flags) | static_cast<uint32_t>(engine::render::MaterialFlags::SoftVolume));
					}
					idx = materialCache.CreateMaterial(m_vkDeviceContext.GetDevice(), mat);
					if (transmissive && idx != materialCache.GetDefaultMaterialIndex())
						m_transmissiveMaterials.insert(idx);
				}
			}
			else if (engine::world::scatter::UsesKitTextures(matName))
			{
				engine::world::scatter::TrimTextureSet trim;
				engine::render::TextureHandle bc;
				if (engine::world::scatter::ResolveTrimTextures(matName, meshPath, trim))
					bc = m_assetRegistry.LoadTexture(meshDir + trim.baseColor, /*useSrgb*/ true);
				if (bc.IsValid())
				{
					mat.baseColor = bc;
					if (trim.normal) if (auto n = m_assetRegistry.LoadTexture(meshDir + trim.normal, false); n.IsValid()) mat.normal = n;
					if (trim.orm) if (auto o = m_assetRegistry.LoadTexture(meshDir + trim.orm, false); o.IsValid()) mat.orm = o;
				}
				else
				{
					uint8_t r = 200, g = 195, b = 185;
					engine::world::scatter::FallbackFlatColor(matName, meshPath, r, g, b);
					mat.baseColor = SolidColorTexture(r, g, b);
				}
				idx = materialCache.CreateMaterial(m_vkDeviceContext.GetDevice(), mat);
			}
			else if (engine::world::scatter::IsWornPavingMaterial(matName))
			{
				// Playtest du 17/12/2026 (soir) : dalles des rues et des places (RockPath_*) sans
				// texture ni couleur de sommet, donc blanches ; pierre usée et salie par le temps.
				const engine::render::TextureHandle bc = m_assetRegistry.LoadTexture(
					meshDir + std::string(engine::world::scatter::kWornPavingBaseColor), /*useSrgb*/ true);
				if (bc.IsValid())
				{
					mat.baseColor = bc;
					if (auto n = m_assetRegistry.LoadTexture(meshDir + std::string(engine::world::scatter::kWornPavingNormal), false); n.IsValid())
						mat.normal = n;
					if (auto o = m_assetRegistry.LoadTexture(meshDir + std::string(engine::world::scatter::kWornPavingOrm), false); o.IsValid())
						mat.orm = o;
				}
				else
					mat.flags = engine::render::MaterialFlags::VertexColorAlbedo; // texture absente : rendu d'avant
				idx = materialCache.CreateMaterial(m_vkDeviceContext.GetDevice(), mat);
			}
			else
			{
				mat.flags = engine::render::MaterialFlags::VertexColorAlbedo;
				idx = materialCache.CreateMaterial(m_vkDeviceContext.GetDevice(), mat);
			}
			// Playtest ORA-01/02 — étoffes au vent : le matériau est marqué ; seuls les sommets
			// portant un poids (COLOR_0 alpha < 1) bougent, les autres meshes d'étoffe restent fixes.
			if (matName.rfind("MI_Decor_Cloth", 0) == 0 && idx != materialCache.GetDefaultMaterialIndex())
				m_windSwayMaterials.insert(idx);
			// METEO.1 — herbes, cultures et feuillages (les nénuphars et lentilles d'eau restent à plat).
			if ((matName.rfind("Leaves", 0) == 0 || matName.rfind("Flowers", 0) == 0 || matName.rfind("MI_Decor_Leaves", 0) == 0
					|| matName.rfind("MI_Decor_Plant", 0) == 0) && matName.find("Lily") == std::string::npos
				&& matName.find("Duckweed") == std::string::npos && idx != materialCache.GetDefaultMaterialIndex())
				m_foliageSwayMaterials.insert(idx);
			m_scatterMatCache.emplace(key, idx);
			return idx;
		};

		for (const std::string& matName : matOrder)
		{
			const std::vector<uint32_t>& idxs = idxByMat[matName];
			if (idxs.empty()) continue;
			engine::render::MeshHandle mh = m_assetRegistry.CreateMeshFromData(
				cpu->vertices.data(), static_cast<uint32_t>(cpu->vertices.size()),
				idxs.data(), static_cast<uint32_t>(idxs.size()));
			if (!mh.IsValid()) continue;
			PropPart part;
			part.mesh = mh;
			part.materialIndex = resolveMaterial(matName, repByMat[matName]);
			part.highlightMaterialIndex = part.materialIndex;
			out.push_back(part);
		}
		return !out.empty();
	}

	void Engine::AddScatterInstance(uint32_t meshId, const engine::math::Mat4& model, uint8_t cullClass,
		uint8_t flags, bool solid, bool buildingPiece, float collisionRadius, const InstanceTarget& target)
	{
		if (meshId >= m_scatterMeshes.size() || !m_scatterMeshes[meshId].valid) return;
		const ScatterMeshGpu& mesh = m_scatterMeshes[meshId];
		engine::world::scatter::ScatterItem item;
		item.model = model;
		item.meshId = meshId;
		item.cullClass = cullClass;
		item.flags = flags;
		engine::math::Vec3 wMin{}, wMax{};
		engine::world::scatter::TransformBounds(model, mesh.localMin, mesh.localMax, item.center, item.radius, wMin, wMax);
		const uint32_t index = target.field->Add(item);
		(void)index;
		if (!solid) return;
		const float cx = model.m[12], cz = model.m[14];
		if (buildingPiece)
		{
			// Rayon auto : demi-diagonale XZ de l'AABB monde (borne supérieure de
			// l'empreinte ; le catalogue de pièces prend le relais pour les murs).
			const float ex = 0.5f * (wMax.x - wMin.x), ez = 0.5f * (wMax.z - wMin.z);
			RegisterBuildingPieceCollision(m_scatterField.MeshPaths()[meshId], model,
				0.5f * (wMin.x + wMax.x), 0.5f * (wMin.z + wMax.z), std::sqrt(ex * ex + ez * ez), wMin.y, wMax.y, collisionRadius,
				*target.collider);
			return;
		}
		// Décor dont le mesh a des boîtes au catalogue de collision (grandes portes de
		// l'Oracle…) : ces boîtes l'emportent sur le cylindre. Sans cela, un décor nommé
		// « door » devenait un passage franchissable et l'on traversait la porte fermée.
		{
			const std::string& path = m_scatterField.MeshPaths()[meshId];
			std::string base = path;
			if (const auto sl = base.find_last_of("/\\"); sl != std::string::npos) base = base.substr(sl + 1);
			if (const auto dot = base.find_last_of('.'); dot != std::string::npos) base = base.substr(0, dot);
			const auto* piece = m_buildingCollisionCatalog.Lookup(base);
			if (piece != nullptr && !piece->passable && !piece->boxes.empty())
			{
				const float ex = 0.5f * (wMax.x - wMin.x), ez = 0.5f * (wMax.z - wMin.z);
				RegisterBuildingPieceCollision(path, model, 0.5f * (wMin.x + wMax.x), 0.5f * (wMin.z + wMax.z),
					std::sqrt(ex * ex + ez * ez), wMin.y, wMax.y, collisionRadius, *target.collider);
				return;
			}
		}
		// Décor (tronc, rocher, mobilier) : cylindre autour du pivot, dessus
		// marchable (comportement historique de LoadScenery / BuildPropFromMesh).
		float radius = collisionRadius;
		if (radius <= 0.0f)
		{
			const float ex = std::max(std::fabs(wMax.x - cx), std::fabs(wMin.x - cx));
			const float ez = std::max(std::fabs(wMax.z - cz), std::fabs(wMin.z - cz));
			radius = std::max(0.3f, std::min(ex, ez));
		}
		std::string lower = m_scatterField.MeshPaths()[meshId];
		for (char& ch : lower) if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
		engine::gameplay::PropCylinder cyl{ cx, cz, radius, wMin.y, wMax.y };
		cyl.passable = lower.find("door") != std::string::npos;
		cyl.stair = lower.find("stair") != std::string::npos || lower.find("escalier") != std::string::npos;
		target.collider->AddCylinder(cyl);
	}

	void Engine::AddFarProxyBox(engine::world::scatter::FarProxyShape shape, const char* family,
		const engine::math::Mat4& frame, const engine::math::Vec3& lo, const engine::math::Vec3& hi,
		const InstanceTarget& target)
	{
		namespace sc = engine::world::scatter;
		if (target.farProxy == nullptr || shape == sc::FarProxyShape::None) return;
		const float ex = hi.x - lo.x, ey = hi.y - lo.y, ez = hi.z - lo.z;
		if (std::max({ ex, ey, ez }) < sc::kFarProxyMinExtentM || ex <= 0.0f || ey <= 0.0f || ez <= 0.0f) return;
		const uint32_t meshId = m_scatterField.InternMesh(sc::FarProxyMeshPath(shape, family));
		if (!EnsureScatterMesh(meshId)) return;
		// Mesh unitaire (X, Z ∈ [-0,5 ; 0,5], Y ∈ [0 ; 1]) mis à l'échelle de la boîte, posé
		// sur sa base ; faîtage du toit le long du plus grand côté (X local du mesh).
		float sx = ex, sz = ez, yaw = 0.0f;
		if (shape == sc::FarProxyShape::Gable && ez > ex) { yaw = 1.5707963f; std::swap(sx, sz); }
		engine::math::Mat4 scale = engine::math::Mat4::Identity();
		scale.m[0] = sx * sc::kFarProxyInset;
		scale.m[5] = ey * sc::kFarProxyInset;
		scale.m[10] = sz * sc::kFarProxyInset;
		const engine::math::Mat4 model = frame
			* engine::math::Mat4::Translate(engine::math::Vec3{ 0.5f * (lo.x + hi.x), lo.y, 0.5f * (lo.z + hi.z) })
			* engine::math::Mat4::RotateY(yaw) * scale;
		const ScatterMeshGpu& mesh = m_scatterMeshes[meshId];
		sc::ScatterItem item;
		item.model = model;
		item.meshId = meshId;
		item.cullClass = 0;
		item.flags = sc::kScatterItemFlagFarProxy;
		engine::math::Vec3 wMin{}, wMax{};
		sc::TransformBounds(model, mesh.localMin, mesh.localMax, item.center, item.radius, wMin, wMax);
		(void)target.farProxy->Add(item);
	}

	void Engine::AddFarProxyForPiece(uint32_t meshId, const engine::math::Mat4& model, uint8_t cullClass,
		uint8_t flags, const InstanceTarget& target)
	{
		namespace sc = engine::world::scatter;
		if (target.farProxy == nullptr || cullClass != 0) return;
		if (meshId >= m_scatterMeshes.size() || !m_scatterMeshes[meshId].valid) return;
		const ScatterMeshGpu& mesh = m_scatterMeshes[meshId];
		const bool piece = (flags & engine::world::instances::kScatterFlagBuildingPiece) != 0u;
		const std::string& path = m_scatterField.MeshPaths()[meshId];
		const sc::FarProxyShape shape = sc::ClassifyFarProxy(path);
		// Arbres, rochers, mobilier : rien (les arbres ont leur propre horizon boisé).
		if (!piece && shape == sc::FarProxyShape::None) return;
		if (shape == sc::FarProxyShape::Self)
		{
			// RND-07 : pont de pierre, même mesh et même matrice (ScatterPartsForDistance choisit
			// le niveau le plus léger), affiché là où la pièce réelle ne l'est plus.
			sc::ScatterItem item;
			item.model = model;
			item.meshId = meshId;
			item.cullClass = 0;
			item.flags = sc::kScatterItemFlagFarProxy;
			engine::math::Vec3 wMin{}, wMax{};
			sc::TransformBounds(model, mesh.localMin, mesh.localMax, item.center, item.radius, wMin, wMax);
			(void)target.farProxy->Add(item);
			return;
		}
		if (!mesh.lodParts[2].empty())
		{
			// Bâti doté d'un billboard (façade, flèche, tour de l'atelier décors) : sa copie
			// lointaine prend le relais du billboard au-delà de cull_billboard_m (même mesh,
			// ScatterPartsForDistance choisit le BB).
			sc::ScatterItem item;
			item.model = model;
			item.meshId = meshId;
			item.cullClass = 0;
			item.flags = sc::kScatterItemFlagFarBillboard;
			engine::math::Vec3 wMin{}, wMax{};
			sc::TransformBounds(model, mesh.localMin, mesh.localMax, item.center, item.radius, wMin, wMax);
			(void)target.farProxy->Add(item);
			return;
		}
		// Murs, tours, remparts et toitures sans billboard : bloc, toit ou flèche.
		if (shape == sc::FarProxyShape::None) return;
		AddFarProxyBox(shape, sc::FarProxyFamily(path, shape), model, mesh.localMin, mesh.localMax, target);
	}

	engine::render::AerialFogRange Engine::ResolveFogRange(const engine::RenderState& rs) const
	{
		float fogStart = static_cast<float>(m_cfg.GetDouble("world.fog.start_m", 35.0));
		float fogEnd = static_cast<float>(m_cfg.GetDouble("world.fog.end_m", 85.0));
		if (!m_cellWorld || fogEnd <= fogStart) return { fogStart, fogEnd, 0.0f };
		// Horizon boisé (22/11/2026) : le préréglage graphique réduit la portée du
		// décor (scatterScale) et du terrain ; le fondu total ne doit pas dépasser
		// la plus lointaine des deux, sinon arbres et bord du terrain « sautent »
		// au lieu de se fondre dans l'horizon (Basse : 210 m, Moyenne : 280 m...).
		const float scale = m_viewDistance.scatterScale;
		const float trees = std::max(static_cast<float>(m_cfg.GetDouble("world.scatter.cull_large_m", 150.0)),
			static_cast<float>(m_cfg.GetDouble("world.scatter.cull_billboard_m", 0.0))) * scale;
		// v1.0.145 — horizon des villes : world.fog.horizon_m (× facteur du préréglage)
		// repousse le fondu total au-delà des arbres pour qu'une capitale (silhouettes
		// lointaines du bâti) reste lisible de loin ; 0 / absent = comportement d'avant.
		const float horizon = static_cast<float>(m_cfg.GetDouble("world.fog.horizon_m", 0.0)) * scale;
		const float limit = std::min(std::max(trees, horizon), m_viewDistance.terrainDrawM);
		if (limit > 0.0f && fogEnd > limit)
		{
			fogEnd = limit;
			fogStart = std::min(fogStart, fogEnd * 0.5f); // garde un rayon clair autour du joueur (25/11/2026 : 0,35 -> 0,5)
		}
		// Playtest TRV-13 / ORH-12 (15/12/2026) : à 400 m au-dessus de Lhynn, l'image était
		// entièrement blanche (le sol était plus loin que le fondu total). Le brouillard est
		// une couche près du sol : la hauteur de la caméra au-dessus du terrain repousse le
		// début et la fin du fondu d'autant (sans effet au sol). RND-09 (23/12/2026) : sans
		// jamais dépasser le bord du relief dessiné (AerialFogRange.h).
		const float above = rs.camera.position.y
			- m_terrainCollider.GroundHeightAt(rs.camera.position.x, rs.camera.position.z);
		return ApplyWeatherToFog(engine::render::ResolveAerialFogRange(fogStart, fogEnd, above, m_cellTerrainDrawDistanceM,
			rs.camera.farZ, m_landShare));
	}

	Engine::InstanceTarget Engine::LegacyInstanceTarget()
	{
		InstanceTarget t;
		t.field = &m_scatterField;
		t.collider = &m_worldCollider;
		t.ground = [this](float x, float z) { return m_terrainCollider.GroundHeightAt(x, z); };
		return t;
	}

	void Engine::LoadScatterWorld()
	{
		if (!m_pipeline) return;
		const std::string zone = m_cfg.GetString("world.active_zone", "");
		std::string rel = m_cfg.GetString("world.scatter_path", "");
		if (rel.empty() && !zone.empty()) rel = "instances/zone_" + zone + "/scatter.bin";
		if (rel.empty()) return;
		const size_t placed = LoadScatterInto(rel, LegacyInstanceTarget());
		LOG_INFO(Render, "[Scatter] '{}' : {} instance(s) posee(s), {} mesh(es) partage(s) ; collisions {} cylindre(s) / {} boite(s)",
			rel, placed, m_scatterField.MeshPaths().size(),
			m_worldCollider.CylinderCount(), m_worldCollider.BoxCount());
	}

	size_t Engine::LoadScatterInto(const std::string& rel, const InstanceTarget& target)
	{
		if (!m_pipeline || target.field == nullptr || target.collider == nullptr || !target.ground) return 0;
		const std::vector<uint8_t> bytes = engine::platform::FileSystem::ReadAllBytesContent(m_cfg, rel);
		if (bytes.empty())
		{
			LOG_DEBUG(Render, "[Scatter] aucun scatter.bin ('{}')", rel);
			return 0;
		}
		engine::world::instances::ScatterFile file;
		std::string err;
		if (!engine::world::instances::LoadScatterBin(bytes, file, err))
		{
			LOG_WARN(Render, "[Scatter] '{}' invalide : {}", rel, err);
			return 0;
		}
		return PlaceScatterFile(file, target, rel);
	}

	size_t Engine::PlaceScatterFile(const engine::world::instances::ScatterFile& file,
		const InstanceTarget& target, const std::string& label, size_t first, size_t count)
	{
		if (!m_pipeline || target.field == nullptr || target.collider == nullptr || !target.ground) return 0;
		const std::string& rel = label;
		// Les identifiants de mesh sont ceux de la table PARTAGÉE (m_scatterField) :
		// les champs des cellules du monde « Royaumes » s'y réfèrent aussi.
		std::vector<uint32_t> remap(file.meshPaths.size(), 0u);
		for (size_t i = 0; i < file.meshPaths.size(); ++i)
			remap[i] = m_scatterField.InternMesh(file.meshPaths[i]);

		using engine::world::instances::kScatterFlagBuildingPiece;
		using engine::world::instances::kScatterFlagSolid;
		size_t placed = 0, skipped = 0;
		const size_t end = (first >= file.instances.size()) ? first
			: first + std::min(count, file.instances.size() - first);
		for (size_t k = first; k < end; ++k)
		{
			const auto& in = file.instances[k];
			// Playtest du 17/12/2026 : la fumée du puits de l'Oracle n'est plus le mesh figé
			// (tubes translucides invisibles en jeu) mais une colonne animée (VortexPass, mode 2).
			if (in.meshIndex < file.meshPaths.size()
				&& file.meshPaths[in.meshIndex].find("Oracle_Hole_Smoke") != std::string::npos)
			{
				const float sx = m_renderFrame.ToRenderX(static_cast<double>(in.x));
				const float sz = m_renderFrame.ToRenderZ(static_cast<double>(in.z));
				const float lx = static_cast<float>(static_cast<double>(in.x) - target.originX);
				const float lz = static_cast<float>(static_cast<double>(in.z) - target.originZ);
				const float baseY = target.ground(lx, lz) + in.yOffset;
				bool known = false;
				for (const SmokeColumn& sc : m_smokeColumns)
					known = known || (std::fabs(sc.x - sx) < 1.0f && std::fabs(sc.z - sz) < 1.0f);
				if (!known)
				{
					m_smokeColumns.push_back(SmokeColumn{ sx, baseY, sz, in.scale < 0.9f });
					LOG_INFO(Render, "[Scatter] fumee du puits de l'Oracle : colonne animee ({:.1f}, {:.1f}, {:.1f})", sx, baseY, sz);
				}
				continue;
			}
			const uint32_t meshId = remap[in.meshIndex];
			if (!EnsureScatterMesh(meshId)) { ++skipped; continue; }
			const ScatterMeshGpu& mesh = m_scatterMeshes[meshId];
			// Position dans le repère de la cible (globale − origine de la cible).
			const float px = static_cast<float>(static_cast<double>(in.x) - target.originX);
			const float pz = static_cast<float>(static_cast<double>(in.z) - target.originZ);
			const float ground = target.ground(px, pz);
			const bool piece = (in.flags & kScatterFlagBuildingPiece) != 0u;
			float y = ground + in.yOffset;
			if (!piece)
			{
				// Ancrage au sol (comme BuildPropFromMesh) : le point le PLUS BAS du
				// mesh orienté repose sur le terrain, puis le décalage de la donnée
				// (enfoncement léger des troncs/rochers) s'applique.
				const engine::math::Mat4 probe = engine::world::scatter::ComposeInstanceMatrix(
					{ px, 0.0f, pz }, in.yawDeg, in.tiltDeg, in.scale);
				engine::math::Vec3 c{}, lo{}, hi{};
				float r = 0.0f;
				engine::world::scatter::TransformBounds(probe, mesh.localMin, mesh.localMax, c, r, lo, hi);
				y = ground - lo.y + in.yOffset;
			}
			const engine::math::Mat4 model = engine::world::scatter::ComposeInstanceMatrix(
				{ px, y, pz }, in.yawDeg, in.tiltDeg, in.scale);
			AddScatterInstance(meshId, model, in.cullClass, in.flags,
				(in.flags & kScatterFlagSolid) != 0u, piece, in.collisionRadius, target);
			AddFarProxyForPiece(meshId, model, in.cullClass, in.flags, target); // v1.0.145
			++placed;
		}
		if (skipped > 0)
			LOG_INFO(Render, "[Scatter] '{}' : {} instance(s) ignoree(s) (mesh absent)", rel, skipped);
		return placed;
	}

	bool Engine::EnsureScatterInstanceBuffer(uint32_t slot, uint32_t capacity)
	{
		if (slot >= kScatterFrameSlots) return false;
		if (m_scatterInstBuf[slot] != VK_NULL_HANDLE && m_scatterInstCapacity[slot] >= capacity) return true;
		VkDevice device = m_vkDeviceContext.GetDevice();
		// Le slot n'a plus été utilisé depuis kScatterFrameSlots frames : sa
		// libération immédiate est sûre (au plus 2 frames en vol).
		if (m_scatterInstBuf[slot] != VK_NULL_HANDLE)
		{
			vkDestroyBuffer(device, m_scatterInstBuf[slot], nullptr);
			vkFreeMemory(device, m_scatterInstMem[slot], nullptr);
			m_scatterInstBuf[slot] = VK_NULL_HANDLE;
			m_scatterInstMem[slot] = VK_NULL_HANDLE;
			m_scatterInstMapped[slot] = nullptr;
			m_scatterInstCapacity[slot] = 0;
		}
		uint32_t cap = 16384u;
		while (cap < capacity) cap *= 2u;
		VkBufferCreateInfo bi{};
		bi.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
		bi.size = static_cast<VkDeviceSize>(cap) * engine::render::kInstanceMatrixSizeBytes;
		bi.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
		bi.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
		if (vkCreateBuffer(device, &bi, nullptr, &m_scatterInstBuf[slot]) != VK_SUCCESS)
		{
			m_scatterInstBuf[slot] = VK_NULL_HANDLE;
			LOG_ERROR(Render, "[Scatter] vkCreateBuffer (instances, {} mat4) ECHEC", cap);
			return false;
		}
		VkMemoryRequirements req{};
		vkGetBufferMemoryRequirements(device, m_scatterInstBuf[slot], &req);
		VkPhysicalDeviceMemoryProperties props{};
		vkGetPhysicalDeviceMemoryProperties(m_vkDeviceContext.GetPhysicalDevice(), &props);
		uint32_t type = UINT32_MAX;
		for (uint32_t i = 0; i < props.memoryTypeCount; ++i)
		{
			const VkMemoryPropertyFlags f = props.memoryTypes[i].propertyFlags;
			if ((req.memoryTypeBits & (1u << i)) && (f & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) && (f & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT))
			{
				type = i;
				break;
			}
		}
		VkMemoryAllocateInfo ai{};
		ai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
		ai.allocationSize = req.size;
		ai.memoryTypeIndex = type;
		if (type == UINT32_MAX || vkAllocateMemory(device, &ai, nullptr, &m_scatterInstMem[slot]) != VK_SUCCESS)
		{
			vkDestroyBuffer(device, m_scatterInstBuf[slot], nullptr);
			m_scatterInstBuf[slot] = VK_NULL_HANDLE;
			m_scatterInstMem[slot] = VK_NULL_HANDLE;
			LOG_ERROR(Render, "[Scatter] allocation memoire HOST_VISIBLE des instances ECHEC");
			return false;
		}
		vkBindBufferMemory(device, m_scatterInstBuf[slot], m_scatterInstMem[slot], 0);
		if (vkMapMemory(device, m_scatterInstMem[slot], 0, VK_WHOLE_SIZE, 0, &m_scatterInstMapped[slot]) != VK_SUCCESS)
		{
			vkDestroyBuffer(device, m_scatterInstBuf[slot], nullptr);
			vkFreeMemory(device, m_scatterInstMem[slot], nullptr);
			m_scatterInstBuf[slot] = VK_NULL_HANDLE;
			m_scatterInstMem[slot] = VK_NULL_HANDLE;
			m_scatterInstMapped[slot] = nullptr;
			return false;
		}
		m_scatterInstCapacity[slot] = cap;
		return true;
	}

	void Engine::DestroyScatterResources()
	{
		if (!m_vkDeviceContext.IsValid()) return;
		VkDevice device = m_vkDeviceContext.GetDevice();
		for (uint32_t s = 0; s < kScatterFrameSlots; ++s)
		{
			if (m_scatterInstMapped[s] && m_scatterInstMem[s] != VK_NULL_HANDLE) vkUnmapMemory(device, m_scatterInstMem[s]);
			if (m_scatterInstBuf[s] != VK_NULL_HANDLE) vkDestroyBuffer(device, m_scatterInstBuf[s], nullptr);
			if (m_scatterInstMem[s] != VK_NULL_HANDLE) vkFreeMemory(device, m_scatterInstMem[s], nullptr);
			m_scatterInstBuf[s] = VK_NULL_HANDLE;
			m_scatterInstMem[s] = VK_NULL_HANDLE;
			m_scatterInstMapped[s] = nullptr;
			m_scatterInstCapacity[s] = 0;
		}
		// Les meshes GPU appartiennent à l'AssetRegistry (détruit ensuite).
		m_scatterMeshes.clear();
		m_scatterField.Clear();
		m_scatterMatCache.clear();
		m_transmissiveMaterials.clear();
		m_windSwayMaterials.clear();
		m_foliageSwayMaterials.clear();
		m_transmissiveBatches.clear();
		m_transmissiveInstBuffer = VK_NULL_HANDLE;
	}

	void Engine::GatherScatterLayers(std::vector<ScatterLayer>& out) const
	{
		out.clear();
		if (m_scatterField.Count() > 0)
			out.push_back({ &m_scatterField, 0.0f, 0.0f, 0u, 0u });
		// Monde « Royaumes » : un champ par cellule résidente, en coordonnées locales
		// à la cellule, décalé par son centre exprimé dans le repère de rendu.
		for (const CellRenderTile& tile : m_cellTiles)
		{
			if (!tile.scatter || tile.scatter->Count() == 0)
				continue;
			const engine::world::cells::CellPoint c = m_renderFrame.CellCenterRender(tile.cell);
			const std::uint32_t id = 1u + ((static_cast<std::uint32_t>(tile.cell.n) & 7u) << 3
				| (static_cast<std::uint32_t>(tile.cell.e) & 7u));
			out.push_back({ tile.scatter.get(), static_cast<float>(c.x), static_cast<float>(c.z), id, 0u });
		}
		// FORET.1 — forêt de remplissage (même repère local que le décor stocké).
		for (const CellRenderTile& tile : m_cellTiles)
		{
			if (!tile.filler || tile.filler->Count() == 0)
				continue;
			const engine::world::cells::CellPoint c = m_renderFrame.CellCenterRender(tile.cell);
			const std::uint32_t id = 1u + ((static_cast<std::uint32_t>(tile.cell.n) & 7u) << 3
				| (static_cast<std::uint32_t>(tile.cell.e) & 7u));
			out.push_back({ tile.filler.get(), static_cast<float>(c.x), static_cast<float>(c.z), id, kScatterFillerItemBase });
		}
		// v1.0.145 — silhouettes lointaines du bâti (dessinées seulement au-delà du culling du bâti).
		for (const CellRenderTile& tile : m_cellTiles)
		{
			if (!tile.farProxy || tile.farProxy->Count() == 0)
				continue;
			const engine::world::cells::CellPoint c = m_renderFrame.CellCenterRender(tile.cell);
			const std::uint32_t id = 1u + ((static_cast<std::uint32_t>(tile.cell.n) & 7u) << 3
				| (static_cast<std::uint32_t>(tile.cell.e) & 7u));
			out.push_back({ tile.farProxy.get(), static_cast<float>(c.x), static_cast<float>(c.z), id, kScatterFarProxyItemBase, true });
		}
	}

	void Engine::CollectScatterOccluders(const engine::math::Vec3& camera, const engine::math::Vec3& focus,
		std::vector<engine::render::OccluderSphere>& out) const
	{
		// (pas de « near » : macro vide sous Windows via windef.h)
		PROFILE_SCOPE("ScatterOccluders");
		static thread_local std::vector<uint32_t> nearIdx;
		static thread_local std::vector<ScatterLayer> layers;
		GatherScatterLayers(layers);
		for (uint32_t li = 0; li < static_cast<uint32_t>(layers.size()); ++li)
		{
			const ScatterLayer& layer = layers[li];
			const engine::math::Vec3 camL{ camera.x - layer.offsetX, camera.y, camera.z - layer.offsetZ };
			const engine::math::Vec3 focusL{ focus.x - layer.offsetX, focus.y, focus.z - layer.offsetZ };
			layer.field->GatherNearSegment(camL, focusL, 0.6f, nearIdx);
			for (uint32_t idx : nearIdx)
			{
				const auto& it = layer.field->Item(idx);
				const engine::math::Vec3 center{ it.center.x + layer.offsetX, it.center.y, it.center.z + layer.offsetZ };
				engine::render::OccluderSphere occ{ ScatterOccluderId(layer.id, layer.itemBase + idx), center, it.radius };
				// FIX.22 — boîte monde de l'instance (AABB du mesh transformée) : test d'occlusion
				// serré, un plancher sous le joueur n'est plus estompé.
				if (it.meshId < m_scatterMeshes.size() && m_scatterMeshes[it.meshId].valid)
				{
					const ScatterMeshGpu& mesh = m_scatterMeshes[it.meshId];
					engine::math::Vec3 c{}, lo{}, hi{};
					float r = 0.0f;
					engine::world::scatter::TransformBounds(it.model, mesh.localMin, mesh.localMax, c, r, lo, hi);
					occ.hasBox = true;
					// Playtest ORH-13 (15/12/2026) : arbres et buissons proches devenaient
					// translucides sans masquer le personnage. La boîte englobante d'un houppier
					// (rond) est vide dans ses coins : on la resserre de 25 % en X et Z autour de
					// son centre, pour ne fondre que ce qui est vraiment entre caméra et joueur.
					const float shrinkX = (hi.x - lo.x) * 0.125f;
					const float shrinkZ = (hi.z - lo.z) * 0.125f;
					occ.boxMin = engine::math::Vec3{ lo.x + shrinkX + layer.offsetX, lo.y, lo.z + shrinkZ + layer.offsetZ };
					occ.boxMax = engine::math::Vec3{ hi.x - shrinkX + layer.offsetX, hi.y, hi.z - shrinkZ + layer.offsetZ };
				}
				out.push_back(occ);
			}
		}
	}

	void Engine::RecordScatterGeometry(VkCommandBuffer cmd, engine::render::Registry& reg,
		const engine::RenderState& rs)
	{
		if (!m_pipeline) return;
		PROFILE_SCOPE("ScatterRecord");
		static thread_local std::vector<ScatterLayer> layers;
		GatherScatterLayers(layers);
		m_perfScatter = {};
		if (layers.empty()) return;
		auto& geom = m_pipeline->GetGeometryPass();
		if (!geom.HasLoadPass()) return;
		auto& materialCache = m_pipeline->GetMaterialDescriptorCache();

		// Seuils de LOD du décor (atelier décors), relus chaque frame comme les distances.
		m_scatterLodM[0] = static_cast<float>(m_cfg.GetDouble("world.scatter.lod1_m", 30.0));
		m_scatterLodM[1] = std::max(m_scatterLodM[0], static_cast<float>(m_cfg.GetDouble("world.scatter.lod2_m", 70.0)));
		m_scatterLodM[2] = std::max(m_scatterLodM[1], static_cast<float>(m_cfg.GetDouble("world.scatter.billboard_m", 110.0)));
		// Distances relues chaque frame (réglage à chaud dans zone.json / config.json).
		engine::world::scatter::CullDistances dist;
		dist.largeM = static_cast<float>(m_cfg.GetDouble("world.scatter.cull_large_m", 150.0));
		dist.mediumM = static_cast<float>(m_cfg.GetDouble("world.scatter.cull_medium_m", 80.0));
		dist.smallM = static_cast<float>(m_cfg.GetDouble("world.scatter.cull_small_m", 42.0));
		// Horizon boisé : les grands objets dotés d'un billboard (<mesh>_BB.gltf) restent
		// visibles jusqu'à world.scatter.cull_billboard_m (0 / absent = pas d'extension) ;
		// les autres (bâti, arbres sans billboard) s'arrêtent toujours à cull_large_m.
		float billboardM = static_cast<float>(m_cfg.GetDouble("world.scatter.cull_billboard_m", 0.0));
		// Monde en cellules : facteur du préréglage « Qualité graphique ».
		if (m_cellWorld)
		{
			dist.largeM *= m_viewDistance.scatterScale;
			dist.mediumM *= m_viewDistance.scatterScale;
			dist.smallM *= m_viewDistance.scatterScale;
			billboardM *= m_viewDistance.scatterScale;
		}
		// Recherche élargie à la portée des billboards ; le tri par mesh se fait ci-dessous.
		engine::world::scatter::CullDistances gatherDist = dist;
		const bool billboardHorizon = billboardM > dist.largeM;
		if (billboardHorizon)
			gatherDist.largeM = billboardM;
		// v1.0.145 — silhouettes lointaines : dessinées au-delà de la distance où le bâti
		// réel s'arrête (dist.largeM ; billboardM pour les monuments à billboard) et jusqu'à
		// world.scatter.far_proxy_m (défaut : plan lointain de la caméra du préréglage).
		const float billboardLimitM = billboardHorizon ? billboardM : dist.largeM;
		float farProxyM = static_cast<float>(m_cfg.GetDouble("world.scatter.far_proxy_m", 0.0));
		if (farProxyM <= 0.0f) farProxyM = m_viewDistance.cameraFarM;
		farProxyM = std::min(farProxyM, std::max(m_viewDistance.cameraFarM, 1.0f));
		const bool farProxyEnabled = m_cellWorld && m_cfg.GetBool("world.scatter.far_proxy", true);
		const engine::world::scatter::CullDistances proxyGatherDist{ farProxyM, farProxyM, farProxyM };

		// Une entrée par (instance × partie) : clé de lot = (mesh GPU, matériau, fondu).
		struct DrawRef { const engine::render::MeshAsset* mesh; uint32_t material; uint32_t fadeQ; uint32_t layer; uint32_t item; };
		static thread_local std::vector<DrawRef> refs;
		refs.clear();
		size_t visibleTotal = 0, itemTotal = 0;
		m_visibleServiceSigns.clear();
		const float signMaxM = static_cast<float>(m_cfg.GetDouble("client.service_sign.max_distance_m", 40.0));
		for (uint32_t li = 0; li < static_cast<uint32_t>(layers.size()); ++li)
		{
			const ScatterLayer& layer = layers[li];
			itemTotal += layer.field->Count();
			// Visibilité dans le repère du champ : caméra décalée, frustum de
			// viewProj × Translate(décalage) (plans exprimés en coordonnées locales).
			const engine::math::Vec3 eyeL{ rs.camera.position.x - layer.offsetX, rs.camera.position.y,
				rs.camera.position.z - layer.offsetZ };
			const engine::math::Mat4 vpLocal = rs.viewProjMatrix
				* engine::math::Mat4::Translate(engine::math::Vec3{ layer.offsetX, 0.0f, layer.offsetZ });
			const engine::world::scatter::Frustum frustum =
				engine::world::scatter::Frustum::FromViewProj(vpLocal.m);
			if (layer.farProxy && !farProxyEnabled) continue;
			layer.field->Gather(eyeL, frustum, layer.farProxy ? proxyGatherDist : gatherDist, m_scatterVisible);
			for (uint32_t idx : m_scatterVisible)
			{
				const auto& it = layer.field->Item(idx);
				if (it.meshId >= m_scatterMeshes.size()) continue;
				const ScatterMeshGpu& meshGpu = m_scatterMeshes[it.meshId];
				if (layer.farProxy)
				{
					// Silhouette : seulement là où les pièces qu'elle remplace ne sont plus dessinées.
					const float hx = it.center.x - eyeL.x, hz = it.center.z - eyeL.z;
					const float limit = (it.flags & engine::world::scatter::kScatterItemFlagFarBillboard) != 0u
						? billboardLimitM : dist.largeM;
					if (!engine::world::scatter::FarProxyVisible(std::sqrt(hx * hx + hz * hz), it.radius, limit, farProxyM))
						continue;
				}
				// Au-delà de cull_large_m (même mesure que ScatterField::Gather : distance
				// horizontale au bord de la sphère), seuls les meshes à billboard restent.
				if (!layer.farProxy && billboardHorizon && it.cullClass == 0 && meshGpu.lodParts[2].empty())
				{
					const float hx = it.center.x - eyeL.x, hz = it.center.z - eyeL.z;
					const float lim = dist.largeM + it.radius;
					if (hx * hx + hz * hz > lim * lim) continue;
				}
				++visibleTotal;
				uint32_t fadeQ = 16u; // 16 = opaque
				if ((it.flags & engine::world::instances::kScatterFlagOccluder) != 0u)
				{
					const float f = m_cameraOcclusionFade.FadeFor(ScatterOccluderId(layer.id, layer.itemBase + idx));
					if (f < 0.999f) fadeQ = static_cast<uint32_t>(std::lround(std::clamp(f, 0.0f, 1.0f) * 15.0f));
				}
				const float ddx = it.center.x - eyeL.x, ddy = it.center.y - eyeL.y, ddz = it.center.z - eyeL.z;
				const float distM = std::sqrt(ddx * ddx + ddy * ddy + ddz * ddz);
				// Enseigne de service : centre du panneau (au-dessus du centre de la boîte,
				// le poteau descend jusqu'au sol), repère de rendu.
				if (!meshGpu.serviceKey.empty() && distM <= signMaxM)
					m_visibleServiceSigns.push_back({ engine::math::Vec3{ it.center.x + layer.offsetX, it.center.y + 0.45f,
						it.center.z + layer.offsetZ }, distM, meshGpu.serviceKey });
				for (const PropPart& part : ScatterPartsForDistance(meshGpu, distM))
				{
					engine::render::MeshAsset* mesh = part.mesh.Get();
					if (mesh == nullptr) continue;
					refs.push_back({ mesh, part.materialIndex, fadeQ, li, idx });
				}
			}
		}
		m_perfScatter.layers = static_cast<uint32_t>(layers.size());
		m_perfScatter.total = itemTotal;
		m_perfScatter.visible = visibleTotal;
		m_perfScatter.parts = refs.size();
		// 05/12/2026 — matériaux transmissifs : retirés du GBuffer, dessinés plus tard par
		// TransmissivePass (passe Water) avec le même tampon d'instances (après les opaques).
		static thread_local std::vector<DrawRef> transRefs;
		transRefs.clear();
		m_transmissiveBatches.clear();
		m_transmissiveInstBuffer = VK_NULL_HANDLE;
		if (!m_transmissiveMaterials.empty())
		{
			const auto mid = std::stable_partition(refs.begin(), refs.end(), [this](const DrawRef& r) {
				return m_transmissiveMaterials.count(r.material) == 0u;
			});
			transRefs.assign(mid, refs.end());
			refs.erase(mid, refs.end());
		}
		if (refs.empty() && transRefs.empty()) return;
		const auto byBatchKey = [](const DrawRef& a, const DrawRef& b) {
			if (a.mesh != b.mesh) return a.mesh < b.mesh;
			if (a.material != b.material) return a.material < b.material;
			if (a.fadeQ != b.fadeQ) return a.fadeQ < b.fadeQ;
			if (a.layer != b.layer) return a.layer < b.layer;
			return a.item < b.item;
		};
		std::sort(refs.begin(), refs.end(), byBatchKey);
		std::sort(transRefs.begin(), transRefs.end(), byBatchKey);

		const uint32_t slot = m_currentFrame % kScatterFrameSlots;
		const uint32_t opaqueCount = static_cast<uint32_t>(refs.size());
		const uint32_t needed = opaqueCount + static_cast<uint32_t>(transRefs.size());
		if (!EnsureScatterInstanceBuffer(slot, needed) || m_scatterInstMapped[slot] == nullptr) return;
		auto* dst = static_cast<uint8_t*>(m_scatterInstMapped[slot]);

		const bool foliageSway = m_cfg.GetBool("render.wind.foliage", true);
		// Écrit les matrices de \p list à partir de l'instance \p base et en fait des lots.
		const auto buildBatches = [&](const std::vector<DrawRef>& list, uint32_t base,
			std::vector<engine::render::InstanceBatch>& out) {
			const uint32_t count = static_cast<uint32_t>(list.size());
			for (uint32_t i = 0; i < count;)
			{
				uint32_t j = i;
				while (j < count && list[j].mesh == list[i].mesh && list[j].material == list[i].material && list[j].fadeQ == list[i].fadeQ)
				{
					// Matrice du champ + décalage de la cellule (translation en m12/m14).
					const ScatterLayer& layer = layers[list[j].layer];
					float model[16];
					std::memcpy(model, layer.field->Item(list[j].item).model.m, sizeof(model));
					model[12] += layer.offsetX;
					model[14] += layer.offsetZ;
					std::memcpy(dst + static_cast<size_t>(base + j) * engine::render::kInstanceMatrixSizeBytes,
						model, engine::render::kInstanceMatrixSizeBytes);
					++j;
				}
				engine::render::InstanceBatch b;
				b.mesh = list[i].mesh;
				b.materialIndex = list[i].material;
				b.materialDescriptorSet = materialCache.GetDescriptorSet();
				b.instanceCount = j - i;
				b.instanceBufferOffset = (base + i) * engine::render::kInstanceMatrixSizeBytes;
				b.fade = list[i].fadeQ >= 16u ? 1.0f : static_cast<float>(list[i].fadeQ) / 15.0f;
				b.windSway = m_windSwayMaterials.count(list[i].material) != 0u;
				b.foliageSway = foliageSway && m_foliageSwayMaterials.count(list[i].material) != 0u;
				out.push_back(b);
				i = j;
			}
		};

		static thread_local std::vector<engine::render::InstanceBatch> batches;
		batches.clear();
		buildBatches(refs, 0u, batches);
		buildBatches(transRefs, opaqueCount, m_transmissiveBatches);
		if (!m_transmissiveBatches.empty())
			m_transmissiveInstBuffer = m_scatterInstBuf[slot];
		m_perfScatter.batches = batches.size();
		if (!batches.empty())
		{
			// Étoffes et feuillages : vent annoncé par le shard, horloge et force d'UpdateWeather.
			geom.SetClothWind(m_windClock, m_weatherSystem.WindDirX(), m_weatherSystem.WindDirZ(), m_windStrength);
		}
		if (!batches.empty())
			geom.RecordInstanced(m_vkDeviceContext.GetDevice(), cmd, reg, m_vkSwapchain.GetExtent(),
				m_fgGBufferAId, m_fgGBufferBId, m_fgGBufferCId, m_fgGBufferVelocityId, m_fgDepthId,
				rs.prevViewProjMatrix.m, rs.viewProjMatrix.m,
				batches.data(), static_cast<uint32_t>(batches.size()), m_scatterInstBuf[slot],
				/*loadExistingGbuffer*/ true);

		if ((m_currentFrame % 120) == 0)
			LOG_DEBUG(Render, "[Scatter] visibles={} draws={} lots={} transmissifs={} (total={}, champs={})",
				visibleTotal, needed, batches.size(), m_transmissiveBatches.size(), itemTotal, layers.size());
	}
}

// ============================================================================
// Monde jouable — lieux du monde : carte (touche M) et bannière d'entrée.
// ============================================================================
namespace engine
{
	void Engine::EnsureWorldPlaces()
	{
		if (m_worldPlacesAttempted)
			return;
		m_worldPlacesAttempted = true;
		// Le monde porte le nom de la zone active (« royaumes ») ; une zone
		// historique (feyhin…) n'a pas de places.json → ni carte ni bannière.
		// Seconde carte : en monde en cellules, celui de la carte résidente (« enfers »).
		const std::string world = m_cellWorld ? std::string(engine::world::cells::WorldIdOf(m_activeCellMap))
			: m_cfg.GetString("world.active_zone", "");
		if (world.empty())
			return;
		std::string err;
		if (m_worldPlaces.LoadFromContent(m_cfg, world, err))
			LOG_INFO(Core, "[WorldPlaces] '{}' : {} villes, {} lieux, {} regions (carte : touche M)",
				world, m_worldPlaces.Cities().size(), m_worldPlaces.Pois().size(), m_worldPlaces.Regions().size());
		else
		{
			LOG_INFO(Core, "[WorldPlaces] pas de lieux pour '{}' ({}) : carte du monde indisponible", world, err);
			return;
		}
		// FIX.12 — tracés vectoriels de la carte (absents d'un monde généré avant FIX.12 :
		// la carte reste utilisable, sans routes ni bâtiments détaillés).
		const std::string featuresRel = "world/" + world + "/map_features.bin";
		const std::vector<uint8_t> bytes = engine::platform::FileSystem::ReadAllBytesContent(m_cfg, featuresRel);
		if (bytes.empty())
			LOG_WARN(Core, "[WorldPlaces] {} absent : routes et batiments non affiches sur la carte (regenerer le monde)", featuresRel);
		else if (!engine::world::mapfeatures::Deserialize(bytes, m_worldMapFeatures, err))
			LOG_WARN(Core, "[WorldPlaces] {} illisible ({}) : routes et batiments non affiches", featuresRel, err);
		else
			LOG_INFO(Core, "[WorldPlaces] carte : {} traces de routes/rues, {} batiments, {} plans d'eau",
				m_worldMapFeatures.roads.size(), m_worldMapFeatures.buildings.size(), m_worldMapFeatures.waters.size());
	}

	void Engine::DrawWorldPlacesHud(ImDrawList* fg, float dw, float dh, float dtSec)
	{
		EnsureWorldPlaces();
		if (!m_worldPlaces.IsLoaded())
			return;
		// Lieux du monde en coordonnées GLOBALES (places.json) : position du joueur convertie.
		engine::math::Vec3 pos = m_characterController.GetPosition();
		if (m_cellWorld)
		{
			pos.x = static_cast<float>(m_renderFrame.ToGlobalX(pos.x));
			pos.z = static_cast<float>(m_renderFrame.ToGlobalZ(pos.z));
		}
		m_placeBanner.Update(m_worldPlaces, pos.x, pos.z, dtSec);
		// v1.0.118 — couleur du nom de zone : écart entre le niveau courant du personnage
		// (XP live, sinon niveau d'entrée) et la bande de niveaux de la région pour sa faction.
		{
			const engine::client::UIModel& model = m_uiModelBinding.GetModel();
			const int level = static_cast<int>(model.playerStats.hasXp ? model.playerStats.level : m_activeCharacterLevel);
			const engine::client::ZoneLevelTone tone = engine::client::ZoneLevelToneFor(
				m_worldPlaces.RegionById(m_placeBanner.ShownRegionId()), m_localFactionId, level);
			engine::render::DrawPlaceBanner(fg, dw, dh, m_placeBanner, tone);
		}
		if (!m_worldMapVisible)
			return;
		engine::render::WorldMapHudInput in;
		in.places = &m_worldPlaces;
		in.mapTexture = m_worldPlaces.MapImage().empty() ? 0u : m_skillIconCache.GetOrLoad(m_worldPlaces.MapImage());
		// Habillage parchemin (25/11/2026) — textures Blender ; 0 si absentes (repli vectoriel).
		in.rollTexture = m_skillIconCache.GetOrLoad("ui/map/map_roll.png", &in.rollTexW, &in.rollTexH);
		in.parchmentTexture = m_skillIconCache.GetOrLoad("ui/map/map_parchment.png");
		in.edgeTexture = m_skillIconCache.GetOrLoad("ui/map/map_edge.png");
		in.playerX = pos.x;
		in.playerZ = pos.z;
		in.playerYaw = m_avatarYaw;
		in.playerFaction = m_localFactionId.c_str();
		in.viewportW = dw;
		in.viewportH = dh;
		// Monde en cellules : carte à découvrir (le reste est voilé) — continent seulement,
		// la carte des Enfers est toujours entièrement visible.
		in.discovery = m_cellWorld && m_activeCellMap == engine::world::cells::CellMap::Royaumes ? &m_mapDiscovery : nullptr;
		// FIX.11 — zoom en mètres visibles (ouverture / zoom maximal).
		in.defaultViewM = static_cast<float>(std::max(10.0, m_cfg.GetDouble("client.world_map.default_view_m", 2000.0)));
		in.minViewM = static_cast<float>(std::max(10.0, m_cfg.GetDouble("client.world_map.min_view_m", 250.0)));
		in.features = &m_worldMapFeatures;
		// Lore v1.0.114 — lieux secrets découverts par CE personnage (reçus du shard).
		in.secretPlaces = &m_uiModelBinding.GetModel().discovery.places;
		in.currentMap = static_cast<uint8_t>(m_cellWorld ? m_activeCellMap : engine::world::cells::CellMap::Royaumes);
		engine::render::DrawWorldMapWindow(&m_worldMapVisible, in, m_worldMapView);
	}
}

// ============================================================================
// FIX.13 — Diagnostic de performance (journal client).
// ============================================================================
namespace engine
{
	void Engine::LogPerfSummary()
	{
		// Dernière frame résolue par le profileur (CPU par scope, GPU par passe).
		if (m_profiler.IsInitialized())
			LOG_INFO(Core, "[Perf] {}", engine::core::FormatProfilerSummary(m_profiler.GetLatestSnapshot(), 6));
		// Volume de la scène : ce que la frame a dû trier, envoyer et tester.
		size_t cyl = m_worldCollider.CylinderCount(), boxes = m_worldCollider.BoxCount();
		for (const CellRenderTile& tile : m_cellTiles)
		{
			if (tile.collider)
			{
				cyl += tile.collider->CylinderCount();
				boxes += tile.collider->BoxCount();
			}
			if (tile.fillerCollider) // FORET.1 — troncs de la forêt de remplissage
				cyl += tile.fillerCollider->CylinderCount();
		}
		const VkExtent2D ext = m_vkSwapchain.GetExtent();
		LOG_INFO(Core, "[Perf] scene : decor visibles={} parties={} lots={} (sur {} dans {} champ(s)) ; cellules={} ; props={} ; collisions={} cyl / {} boites ; ecran={}x{}",
			m_perfScatter.visible, m_perfScatter.parts, m_perfScatter.batches, m_perfScatter.total, m_perfScatter.layers,
			m_cellTiles.size(), m_props.size(), cyl, boxes, ext.width, ext.height);
	}
}
