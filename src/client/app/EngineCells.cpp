// Engine — monde « Royaumes » en cellules de 10 km (étape 3, client).
//
// Le monde est continu en coordonnées GLOBALES (±200 km) ; le moteur, lui,
// travaille dans un repère de RENDU centré sur la cellule du joueur
// (m_renderFrame) pour garder la précision du float. Ce fichier gère :
//   - les réglages du monde en cellules (cellules générées, réglages client) ;
//   - le streaming : heightmaps CPU (collision, pose au sol) dans un grand
//     rayon, terrain GPU + décor instancié + bâtiments dans un rayon proche,
//     déchargement avec hystérésis et destruction GPU différée ;
//   - le contenu « léger » chargé une fois par cellule (PNJ / interactibles,
//     marqueurs de respawn, eau) en coordonnées de rendu ;
//   - le changement d'origine (« rebase ») quand le joueur change de cellule ;
//   - le changement de CARTE (seconde carte « Les Enfers », SwitchCellMap) : une
//     seule carte est résidente à la fois (m_activeCellMap) ; les clés internes
//     (hauteurs, eau, échecs) n'ont donc besoin d'être uniques que dans la carte.
// Les conversions réseau (shard, master) sont faites aux frontières : UIModel
// (snapshots), Engine::UpdateGameplayNet (Input, ForcePosition), sauvegarde de
// position et EnterWorld.

#include "src/client/app/Engine.h"
#include "src/client/app/EngineHelpers.h"

#include "src/client/dialogue/DialogueConfigLoader.h"
#include "src/client/render/terrain/HeightmapLoader.h"
#include "src/client/world/cells/CellSeaFallback.h"
#include "src/client/world/places/WorldPlaces.h"
#include "src/shared/world/water/WaterSurfaces.h"
#include "src/shared/core/Log.h"
#include "src/shared/network/MapDiscoveryPayloads.h"
#include "src/shared/network/ProtocolV1Constants.h"
#include "src/shared/platform/FileSystem.h"

#include "src/shared/world/LunarCalendar.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <sstream>

namespace engine
{
	namespace cells = engine::world::cells;

	namespace
	{
		/// Nombre de frames avant de détruire une tuile retirée (frames en vol + marge).
		constexpr uint64_t kRetiredTileDelayFrames = 4u;

		/// Coin min GLOBAL du terrain d'une cellule : celui de sa heightmap CPU
		/// (terrain.origin_x/z du zone.json) si résidente, sinon le coin théorique.
		cells::CellPoint TerrainMinCorner(const cells::CellHeightFields* heights, cells::CellCoord cell)
		{
			if (heights != nullptr)
				if (const cells::CellHeightTile* t = heights->Find(cell))
					return { t->minX, t->minZ };
			return cells::CellMinCorner(cell);
		}

		/// Lit un fichier binaire du contenu (vide si absent).
		std::vector<uint8_t> ReadContentBytes(const engine::core::Config& cfg, const std::string& rel)
		{
			return engine::platform::FileSystem::ReadAllBytesContent(cfg, rel);
		}
	}

	bool Engine::LoadCellWorldSettings()
	{
		const std::string zone = m_cfg.GetString("world.active_zone", "");
		m_cellWorld = cells::IsCellWorld(zone);
		if (!m_cellWorld)
			return false;

		// Le client démarre toujours sur le continent ; le shard annonce une autre carte
		// (ZoneChange) à l'entrée en monde d'un personnage des Enfers.
		m_activeCellMap = cells::CellMap::Royaumes;
		if (!LoadGeneratedCellsOfActiveMap())
			return true;

		// Réglages client du monde (brouillard, culling du décor, profondeur de champ…) :
		// identiques dans toutes les cellules (importés par le générateur) — on prend
		// ceux de la première, SANS son contenu (PNJ, spawn, chemins propres à la cellule).
		const cells::CellCoord first = m_generatedCells.Cells().front();
		const std::string content = m_cfg.GetString("paths.content", "game/data");
		engine::core::Config cellCfg;
		if (cellCfg.LoadFromFile(content + "/zones/" + cells::CellDirName(first, m_activeCellMap) + "/zone.json"))
		{
			for (const char* prefix : { "world.interactables", "world.default_spawn", "world.cell",
					"world.scatter_path", "world.scenery", "world.test_water" })
				cellCfg.EraseUnderPrefix(prefix);
			const size_t merged = m_cfg.MergeFrom(cellCfg, "world.");
			LOG_INFO(Core, "[Cells] Reglages client de {} fusionnes ({} cle(s))", cells::CellDirName(first, m_activeCellMap), merged);
		}
		// Le monde en cellules n'a pas de bassin de test.
		m_cfg.SetValue("world.test_water.enabled", false);

		// Rayons de streaming et distances de vue : préréglage « Qualité graphique »
		// (réappliqué au boot du rendu, une fois user_settings.json lu).
		ApplyViewDistancePreset();

		// Point d'arrivée au boot (GLOBAL) : centre de la première cellule, ou
		// world.cells.boot_x / boot_z (tests, fond de l'écran de connexion).
		{
			const cells::CellPoint c = cells::CellCenter(first);
			m_cellBootGlobalX = m_cfg.GetDouble("world.cells.boot_x", c.x);
			m_cellBootGlobalZ = m_cfg.GetDouble("world.cells.boot_z", c.z);
		}
		m_renderFrame.SetOriginCell(cells::CellFromPosition(m_cellBootGlobalX, m_cellBootGlobalZ));
		LOG_INFO(Core, "[Cells] Monde en cellules '{}' : {} cellule(s) generee(s), rayons rendu/dechargement/hauteurs = {:.0f}/{:.0f}/{:.0f} m",
			zone, m_generatedCells.Cells().size(), m_cellRenderRadiusM, m_cellUnloadRadiusM, m_cellHeightRadiusM);
		return true;
	}

	bool Engine::LoadGeneratedCellsOfActiveMap()
	{
		m_generatedCells.Clear();
		const std::string world(cells::WorldIdOf(m_activeCellMap));
		engine::client::WorldPlaces places;
		std::string err;
		if (places.LoadFromContent(m_cfg, world, err))
		{
			for (const std::string& lore : places.GeneratedCells())
				if (const std::optional<cells::CellCoord> c = cells::ParseLoreCellId(lore))
					m_generatedCells.Add(*c);
		}
		if (m_generatedCells.Empty())
		{
			LOG_ERROR(Core, "[Cells] Carte '{}' sans cellule generee ({}) : lancer tools/world_gen --world {}", world, err, world);
			return false;
		}
		return true;
	}

	void Engine::LoadCellWorldWater()
	{
		// Eau : TOUTES les cellules générées de la carte active (peu de données) — la
		// passe d'eau est choisie à la construction du FrameGraph, qui exige un mesh valide.
		m_cellWaterGlobal.clear();
		for (const cells::CellCoord& cell : m_generatedCells.Cells())
		{
			const std::string rel = "instances/zone_" + cells::CellDirName(cell, m_activeCellMap) + "/water.bin";
			LOG_DEBUG(Render, "[Cells] Eau '{}'", rel);
			const std::vector<uint8_t> bytes = ReadContentBytes(m_cfg, rel);
			if (bytes.empty())
				continue;
			engine::world::water::WaterScene scene;
			engine::world::water::OceanSectionData oceanIgnored;
			std::string err;
			if (!engine::world::water::LoadWaterBin(std::span<const uint8_t>(bytes), scene, oceanIgnored, err))
			{
				LOG_WARN(Render, "[Cells] water.bin invalide ({}) : {}", rel, err);
				continue;
			}
			m_cellWaterGlobal[cells::CellZoneId(cell, m_activeCellMap)] = std::move(scene);
		}
		RebuildCellWater();
		LOG_INFO(Render, "[Cells] Eau ({}) : {} cellule(s) avec eau", cells::WorldIdOf(m_activeCellMap), m_cellWaterGlobal.size());
	}

	bool Engine::SwitchCellMap(cells::CellMap map)
	{
		if (!m_cellWorld || !m_cellHeights || map == m_activeCellMap)
			return false;
		const cells::CellMap previous = m_activeCellMap;
		LOG_INFO(Core, "[Cells] Changement de carte : {} -> {}", cells::WorldIdOf(previous), cells::WorldIdOf(map));
		const auto t0 = std::chrono::steady_clock::now();

		// 1) Plus aucun chargement en vol (les résultats de l'ancienne carte sont perdus),
		//    puis GPU au repos avant de détruire terrains, props et eau.
		m_cellLoader.Stop();
		m_cellReady.clear();
		VkDevice device = m_vkDeviceContext.IsValid() ? m_vkDeviceContext.GetDevice() : VK_NULL_HANDLE;
		if (device != VK_NULL_HANDLE)
			vkDeviceWaitIdle(device);
		for (CellRenderTile& tile : m_cellTiles)
			if (tile.terrain && device != VK_NULL_HANDLE)
				tile.terrain->Destroy(device);
		m_cellTiles.clear();
		DestroyRetiredCellTiles(true);
		m_cellCollider.SetCells({});

		// 2) Contenu « léger » des cellules : PNJ statiques, leurs props et collisions,
		//    coffre animé, marqueurs de respawn. Rechargés avec les cellules de la carte.
		m_interactables.clear();
		m_interactableNpcAnims.clear();
		m_interactableInRange = -1;
		m_props.clear();
		m_worldCollider.ClearCylinders();
		m_worldCollider.ClearBoxes();
		m_chestLoaded = false;
		m_chestOpen = false;
		m_chestInteractableIndex = -1;
		m_respawnMarkers.clear();
		m_dynamicLights.ClearZoneLights();
		m_ambianceZones.clear();
		m_portalVortices.clear();
		m_smokeColumns.clear();
		m_fireSpots.clear();
		m_signposts.clear();
		m_ambianceDarkness = 0.0f;
		m_cellsWithStaticContent.clear();
		m_failedCells.clear();
		m_remoteSmoothed.clear(); // entités de l'ancienne carte (retirées par les snapshots)

		// 3) Carte active : cellules générées, heightmaps CPU neuves, eau.
		m_activeCellMap = map;
		if (!LoadGeneratedCellsOfActiveMap())
			LOG_ERROR(Core, "[Cells] Carte '{}' indisponible sur ce client (donnees non generees)", cells::WorldIdOf(map));
		m_cellHeights = std::make_unique<cells::CellHeightFields>(&m_renderFrame);
		m_terrainCollider.BindHeightFields(nullptr, m_cellHeights.get());
		LoadCellWorldWater();

		// 4) Données de la carte pour l'interface : POI de quêtes (minimap), lieux et
		//    carte du monde (relus à la prochaine ouverture), bannière d'entrée.
		const std::string world(cells::WorldIdOf(map));
		if (!m_questPoiTable.LoadFrom(m_cfg, "world/" + world + "/quest_poi.json"))
			LOG_WARN(Core, "[Cells] world/{}/quest_poi.json absent : pas de reperes de quete", world);
		m_questPoiTable.SetOrigin(m_renderFrame.OriginX(), m_renderFrame.OriginZ());
		m_worldPlaces = engine::client::WorldPlaces{};
		m_worldMapFeatures = engine::world::mapfeatures::MapFeatures{};
		m_worldPlacesAttempted = false;
		m_placeBanner = engine::client::PlaceBannerTracker{};
		// Carte à découvrir : le continent seulement (cases en attente envoyées avant de partir).
		if (previous == cells::CellMap::Royaumes)
			FlushMapDiscovery();

		// v1.0.149 — transition : voile qui se dissipe (fondu, décision 8b), ciel recapturé
		// pour l'éclairage ambiant ; la Lune n'a ni nuages ni météo (le serveur reste maître
		// de la météo des autres cartes : sa dernière annonce est rétablie au retour).
		m_mapTransitionFade = 1.0f;
		m_iblForceRegen = true;
		ReapplyServerWeather();

		m_cellLoader.Start();
		m_taaHistoryInvalid = true;
		LOG_INFO(Core, "[Cells] Carte '{}' active : {} cellule(s) generee(s) ({} ms)", world, m_generatedCells.Cells().size(),
			std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
		return true;
	}

	bool Engine::FollowServerCellMap()
	{
		if (!m_cellWorld)
			return false;
		const uint32_t zone = m_uiModelBinding.GetModel().playerStats.zoneId;
		if (!cells::IsCellZoneId(zone))
			return false;
		const cells::CellMap map = cells::CellMapOfZoneOr(zone);
		const cells::CellMap previous = m_activeCellMap;
		if (map == m_activeCellMap || !SwitchCellMap(map))
			return false;
		engine::net::ChatMessage line{};
		line.timestampUnixMs = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
			std::chrono::system_clock::now().time_since_epoch()).count());
		line.channel = engine::net::ChatChannel::Server;
		line.sender = "Système";
		// Message neutre : portail, reconnexion ou téléport MJ. v1.0.146 : carte des
		// Intérieurs = exemplaire d'une carte instanciée (porte, renvoi en fin d'épreuve).
		if (map == cells::CellMap::Interieurs)
			line.text = "Vous franchissez le passage.";
		else if (previous == cells::CellMap::Interieurs)
			line.text = "Vous ressortez devant la porte.";
		else if (map == cells::CellMap::Lune)
			line.text = "Les flammes vertes vous emportent : vous arrivez sur la Lune."; // v1.0.149
		else if (previous == cells::CellMap::Lune)
			line.text = "L'arche vous rend à la Terre, au cœur de la Tour Carrée.";
		else
			line.text = map == cells::CellMap::Enfers ? "Vous arrivez dans les Enfers." : "Vous revenez dans les Royaumes.";
		m_chatUi.PushNetworkLine(line);
		return true;
	}

	void Engine::ApplyViewDistancePreset()
	{
		const int64_t preset = std::clamp<int64_t>(
			m_cfg.GetInt("render.quality_preset", engine::client::kDefaultQualityPreset), 0, 3);
		m_viewDistance = engine::client::ResolveViewDistancePreset(preset);
		if (!m_cellWorld)
			return;
		// Rayons de streaming (m, distance au BORD de la cellule). Une clé explicite
		// de config.json (réglage de test) l'emporte sur le préréglage.
		m_cellRenderRadiusM = m_cfg.Has("world.cells.render_radius_m")
			? static_cast<float>(std::clamp(m_cfg.GetDouble("world.cells.render_radius_m", 2500.0), 200.0, 9000.0))
			: m_viewDistance.cellRenderRadiusM;
		m_cellUnloadRadiusM = std::max(m_cellRenderRadiusM + 500.0f, m_cfg.Has("world.cells.unload_radius_m")
			? static_cast<float>(m_cfg.GetDouble("world.cells.unload_radius_m", 3500.0))
			: m_cellRenderRadiusM + 1000.0f);
		m_cellHeightRadiusM = std::max(m_cellUnloadRadiusM,
			static_cast<float>(m_cfg.GetDouble("world.cells.height_radius_m", 6000.0)));
		m_cellTerrainDrawDistanceM = m_cfg.Has("world.cells.terrain_draw_distance_m")
			? static_cast<float>(std::clamp(m_cfg.GetDouble("world.cells.terrain_draw_distance_m", 2500.0), 200.0, 20000.0))
			: m_viewDistance.terrainDrawM;
		for (CellRenderTile& tile : m_cellTiles)
			if (tile.terrain)
				tile.terrain->SetMaxDrawDistance(m_cellTerrainDrawDistanceM);
		ApplyForestFillerSettings();
		LOG_INFO(Core, "[Cells] Distance de vue (preset {}) : camera {:.0f} m, terrain {:.0f} m, rendu/dechargement/hauteurs = {:.0f}/{:.0f}/{:.0f} m, decor x{:.2f}",
			preset, m_viewDistance.cameraFarM, m_cellTerrainDrawDistanceM,
			m_cellRenderRadiusM, m_cellUnloadRadiusM, m_cellHeightRadiusM, m_viewDistance.scatterScale);
	}

	void Engine::InitCellWorldBoot()
	{
		if (!m_cellWorld)
			return;
		// user_settings.json est lu après LoadCellWorldSettings : préréglage réappliqué.
		ApplyViewDistancePreset();
		LOG_INFO(Core, "[Cells] Boot : hauteurs + thread de chargement");
		m_cellHeights = std::make_unique<cells::CellHeightFields>(&m_renderFrame);
		m_cellLoader.Start();
		m_terrainCollider.BindHeightFields(nullptr, m_cellHeights.get());
		// Base des collisions : terrain des cellules (m_terrainCollider) + props des
		// interactibles, ajoutés au fil des cellules (AppendInteractableProps).
		m_worldCollider.SetTerrain(&m_terrainCollider);
		m_worldCollider.ClearCylinders();
		m_worldCollider.ClearBoxes();
		m_cellCollider.SetBase(&m_worldCollider);
		m_uiModelBinding.SetWorldOrigin(m_renderFrame.OriginX(), m_renderFrame.OriginZ());
		m_questPoiTable.SetOrigin(m_renderFrame.OriginX(), m_renderFrame.OriginZ());
		LOG_INFO(Core, "[Cells] Boot : collisions et origine OK, lecture de l'eau ({} cellule(s))", m_generatedCells.Cells().size());

		// Eau de toutes les cellules générées de la carte active (boot : le continent).
		LoadCellWorldWater();
	}

	void Engine::StartMapDiscovery()
	{
		m_mapDiscovery.Reset();
		m_mapDiscoveryActive = m_cellWorld;
		m_mapDiscoveryNextSend = std::chrono::steady_clock::now() + std::chrono::seconds(10);
		if (!m_mapDiscoveryActive)
			return;
		// Carte du personnage : première page ; les suivantes sont demandées à la
		// réception (cf. dispatch de kOpcodeMapDiscoveryResponse).
		const bool sent = m_authUi.SendGenericRequestAsync(engine::network::kOpcodeMapDiscoveryRequest,
			engine::network::BuildMapDiscoveryRequestPayload(0u));
		LOG_INFO(Core, "[MapDiscovery] carte a decouvrir active (demande au master : {})", sent ? "envoyee" : "echec");
	}

	void Engine::UpdateMapDiscovery()
	{
		if (!m_cellWorld)
			return;
		// Build de test (Xvfb, marche automatique) : révélation sans entrée en jeu.
		if (!m_mapDiscoveryActive && std::getenv("LCDLLN_DEBUG_AUTOWALK") == nullptr)
			return;
		// Seconde carte : rien à révéler hors du continent (cases indexées par cellule des Royaumes).
		if (m_activeCellMap != cells::CellMap::Royaumes)
			return;
		const engine::math::Vec3 p = m_characterController.GetPosition();
		const int added = m_mapDiscovery.RevealAround(m_renderFrame.ToGlobalX(p.x), m_renderFrame.ToGlobalZ(p.z));
		if (added > 0)
			LOG_DEBUG(Core, "[MapDiscovery] {} case(s) revelee(s) ({} cellule(s) connues)", added, m_mapDiscovery.CellCount());
		const auto now = std::chrono::steady_clock::now();
		if (now >= m_mapDiscoveryNextSend)
		{
			m_mapDiscoveryNextSend = now + std::chrono::seconds(10);
			FlushMapDiscovery();
		}
	}

	void Engine::FlushMapDiscovery()
	{
		if (!m_mapDiscoveryActive)
			return;
		while (m_mapDiscovery.HasDirty())
		{
			const auto batch = m_mapDiscovery.TakeDirty(engine::network::kMapDiscoveryCellsPerPacket);
			const std::vector<uint8_t> payload = engine::network::BuildMapDiscoveryUpdatePayload(batch);
			if (payload.empty() || !m_authUi.SendGenericRequestAsync(engine::network::kOpcodeMapDiscoveryUpdate, payload))
			{
				// Connexion indisponible : on réessaiera au prochain envoi.
				m_mapDiscovery.MarkDirty(batch);
				LOG_DEBUG(Core, "[MapDiscovery] envoi reporte ({} cellule(s))", batch.size());
				return;
			}
		}
	}

	void Engine::EnterCellWorldAt(double globalX, double globalZ)
	{
		if (!m_cellWorld || !m_cellHeights)
			return;
		const cells::CellCoord cell = cells::CellFromPosition(globalX, globalZ);
		if (cell != m_renderFrame.OriginCell())
			RebaseRenderOrigin(cell);
		// Chargement synchrone de tout ce qui entoure le point d'arrivée.
		UpdateCellStreamingAround(globalX, globalZ, /*synchronous*/ true);
	}

	void Engine::UpdateCellStreaming(bool synchronous)
	{
		if (!m_cellWorld || !m_cellHeights)
			return;
		++m_cellFrameCounter;
		const engine::math::Vec3 p = m_characterController.GetPosition();
		double gx = m_renderFrame.ToGlobalX(p.x);
		double gz = m_renderFrame.ToGlobalZ(p.z);
		// Rebase quand le joueur est entré franchement (≥ 50 m) dans une autre cellule
		// générée : évite d'osciller en longeant la frontière.
		const cells::CellCoord here = cells::CellFromPosition(gx, gz);
		if ((m_cellFrameCounter % 600u) == 0u)
			LOG_DEBUG(Core, "[Cells] joueur rendu=({:.1f},{:.1f}) global=({:.1f},{:.1f}) cellule={} origine={} tuiles={}",
				p.x, p.z, gx, gz, cells::LoreCellId(here), cells::LoreCellId(m_renderFrame.OriginCell()), m_cellTiles.size());
		// Lot D (bug 3) — mer de repli : centrée sur la cellule du JOUEUR (pas sur
		// l'origine, qui ne suit que les cellules générées : un trajet en bateau peut
		// longer des cellules manquantes). Le rebase reconstruit l'eau de lui-même.
		m_cellFallbackSeaCenter = here;
		if (here != m_renderFrame.OriginCell() && m_generatedCells.Contains(here)
			&& cells::DistanceToCellBorder(gx, gz) >= 50.0)
		{
			RebaseRenderOrigin(here);
		}
		UpdateCellStreamingAround(gx, gz, synchronous);
		// Eau reconstruite seulement si l'ensemble des cellules de mer de repli change
		// (passage de cellule près d'une côte) ou si une cellule vient d'échouer.
		{
			static thread_local std::vector<cells::CellCoord> fallback;
			SelectCellFallbackSea(m_cellFallbackSeaCenter, fallback);
			if (m_cellWaterFallbackDirty || fallback != m_cellFallbackSeaCells)
				RebuildCellWater();
		}
		ContinueCellPlacement(synchronous);
		// EAU.6 — mer en vagues autour du joueur.
		UpdateSeaGrid(p);
		UpdateForestFiller(gx, gz);
		DestroyRetiredCellTiles(false);
	}

	void Engine::UpdateCellStreamingAround(double globalX, double globalZ, bool synchronous)
	{
		const auto isFailed = [this](cells::CellCoord c) { return m_failedCells.count(cells::CellZoneId(c, m_activeCellMap)) != 0; };
		const auto hasTile = [this](cells::CellCoord c) {
			return std::any_of(m_cellTiles.begin(), m_cellTiles.end(),
				[&](const CellRenderTile& t) { return t.cell == c; });
		};
		bool changed = false;

		// 0) Résultats du thread de travail : heightmaps intégrées toutes, au plus UNE
		//    tuile de rendu par frame (envois GPU + pose des instances au main thread).
		if (!synchronous)
		{
			m_cellLoader.Poll(m_cellReady);
			bool renderBudget = true;
			for (size_t i = 0; i < m_cellReady.size();)
			{
				cells::CellAssets& a = m_cellReady[i];
				// Résultat d'une autre carte (changement de carte en cours) : ignoré.
				if (a.map != m_activeCellMap)
				{
					m_cellReady.erase(m_cellReady.begin() + static_cast<std::ptrdiff_t>(i));
					continue;
				}
				const double dist = cells::DistanceToCell(a.cell, globalX, globalZ);
				if (!a.heightsOk)
				{
					LOG_WARN(Render, "[Cells] {} : {} (cellule ignoree)", cells::CellDirName(a.cell, m_activeCellMap), a.error);
					MarkCellFailed(a.cell);
					m_cellReady.erase(m_cellReady.begin() + static_cast<std::ptrdiff_t>(i));
					continue;
				}
				const bool renderUseful = a.renderOk && !hasTile(a.cell) && dist <= m_cellUnloadRadiusM;
				if (renderUseful && !renderBudget)
				{
					++i; // tuile prête : intégrée à une frame suivante
					continue;
				}
				if (!m_cellHeights->Has(a.cell) && dist <= m_cellHeightRadiusM + 4000.0)
					IntegrateCellHeights(a);
				if (renderUseful && m_cellHeights->Has(a.cell))
				{
					if (LoadCellTile(a, /*placeAllNow*/ false))
						changed = true;
					renderBudget = false;
				}
				m_cellReady.erase(m_cellReady.begin() + static_cast<std::ptrdiff_t>(i));
			}
		}
		const auto requested = [this](cells::CellCoord c, bool render) {
			if (m_cellLoader.IsPending(c, render))
				return true;
			return std::any_of(m_cellReady.begin(), m_cellReady.end(),
				[&](const cells::CellAssets& a) { return a.cell == c && (a.wantRender || !render); });
		};

		// 1) Tuiles de rendu : retrait au-delà du rayon de déchargement.
		for (size_t i = 0; i < m_cellTiles.size();)
		{
			if (cells::DistanceToCell(m_cellTiles[i].cell, globalX, globalZ) > m_cellUnloadRadiusM)
			{
				RetireCellTile(i);
				changed = true;
				continue;
			}
			++i;
		}

		// 2) Tuiles proches (la plus proche d'abord) : demandées au thread de travail,
		//    ou chargées tout de suite en mode synchrone (boot, téléportation).
		static thread_local std::vector<cells::CellCoord> wanted;
		cells::SelectCellsInRange(globalX, globalZ, m_cellRenderRadiusM, m_generatedCells, wanted);
		for (const cells::CellCoord& cell : wanted)
		{
			if (hasTile(cell) || isFailed(cell))
				continue;
			if (synchronous)
			{
				cells::CellAssets a;
				(void)cells::LoadCellAssets(MakeCellJob(cell, /*wantRender*/ true), a);
				if (!a.heightsOk)
				{
					LOG_WARN(Render, "[Cells] {} : {} (cellule ignoree)", cells::CellDirName(cell, m_activeCellMap), a.error);
					MarkCellFailed(cell);
					continue;
				}
				if (!m_cellHeights->Has(cell))
					IntegrateCellHeights(a);
				if (LoadCellTile(a, /*placeAllNow*/ true))
					changed = true;
				continue;
			}
			if (!requested(cell, true) && m_cellLoader.InFlight() < kCellJobsInFlight)
				m_cellLoader.Request(MakeCellJob(cell, /*wantRender*/ true));
		}

		// 3) Heightmaps CPU (collision, pose au sol, PNJ) : grand rayon.
		cells::SelectCellsInRange(globalX, globalZ, m_cellHeightRadiusM, m_generatedCells, wanted);
		for (const cells::CellCoord& cell : wanted)
		{
			if (m_cellHeights->Has(cell) || isFailed(cell))
				continue;
			if (synchronous)
			{
				(void)EnsureCellHeights(cell);
				continue;
			}
			if (!requested(cell, false) && m_cellLoader.InFlight() < kCellJobsInFlight)
				m_cellLoader.Request(MakeCellJob(cell, /*wantRender*/ false));
		}
		// Heightmaps trop lointaines : libérées (hystérésis de 4 km).
		{
			static thread_local std::vector<cells::CellCoord> resident;
			m_cellHeights->ListCells(resident);
			for (const cells::CellCoord& cell : resident)
				if (cells::DistanceToCell(cell, globalX, globalZ) > m_cellHeightRadiusM + 4000.0)
					m_cellHeights->Remove(cell);
		}
		if (changed)
			RefreshCellOffsets();
	}

	cells::CellAssetJob Engine::MakeCellJob(cells::CellCoord cell, bool wantRender) const
	{
		cells::CellAssetJob job;
		job.cell = cell;
		job.map = m_activeCellMap; // dossier zones/cell_* ou zones/enfers_*
		job.wantRender = wantRender;
		job.baseConfig = m_cfg; // copie : le thread de travail ne lit jamais m_cfg
		return job;
	}

	bool Engine::EnsureCellHeights(cells::CellCoord cell)
	{
		if (m_cellHeights->Has(cell))
			return true;
		cells::CellAssets a;
		if (!cells::LoadCellAssets(MakeCellJob(cell, /*wantRender*/ false), a))
		{
			LOG_WARN(Render, "[Cells] {} : {} (cellule ignoree)", cells::CellDirName(cell, m_activeCellMap), a.error);
			MarkCellFailed(cell);
			return false;
		}
		IntegrateCellHeights(a);
		return true;
	}

	void Engine::IntegrateCellHeights(cells::CellAssets& a)
	{
		const cells::CellCoord cell = a.cell;
		const std::string dir = cells::CellDirName(cell, m_activeCellMap);
		const engine::core::Config& zcfg = a.zoneOnly;
		m_cellHeights->Put(std::move(a.heights));
		LOG_INFO(Render, "[Cells] {} : heightmap CPU residente", dir);

		const uint32_t id = cells::CellZoneId(cell, m_activeCellMap);
		if (m_cellsWithStaticContent.insert(id).second)
		{
			// Interactibles (PNJ, coffres) et marqueurs de respawn, en coordonnées de rendu.
			const size_t before = m_interactables.size();
			AppendInteractables(zcfg, m_renderFrame.OriginX(), m_renderFrame.OriginZ());
			AppendCellLightsAndAmbiance(zcfg, id);
			AppendCellVortices(zcfg, id);
			const std::string markersText = engine::platform::FileSystem::ReadAllTextContent(
				m_cfg, "zones/" + dir + "/respawn_points.txt");
			std::istringstream input(markersText);
			std::string line;
			size_t markers = 0;
			while (std::getline(input, line))
			{
				if (line.empty() || line[0] == '#')
					continue;
				std::istringstream ls(line);
				RespawnMarker marker{};
				std::string typeToken;
				double x = 0.0, y = 0.0, z = 0.0;
				if (!(ls >> marker.zoneId >> typeToken >> x >> y >> z))
					continue;
				if (typeToken == "graveyard") marker.destinationType = 0;
				else if (typeToken == "inn") marker.destinationType = 1;
				else continue;
				marker.x = m_renderFrame.ToRenderX(x);
				marker.z = m_renderFrame.ToRenderZ(z);
				m_respawnMarkers.push_back(marker);
				++markers;
			}
			if (m_interactables.size() != before)
			{
				// Props et collisions des SEULS nouveaux interactibles (les existants et le
				// cache de matériaux sont conservés) ; le coffre animé est chargé une fois
				// (premier coffre rencontré). Les matériaux créés réécrivent le set
				// bindless : on attend que le GPU n'utilise plus la frame précédente.
				if (m_pipeline && m_vkDeviceContext.IsValid())
					vkDeviceWaitIdle(m_vkDeviceContext.GetDevice());
				if (!m_chestLoaded)
					LoadAnimatedChest();
				AppendInteractableProps(before);
			}
			LOG_INFO(Render, "[Cells] {} : {} interactible(s), {} marqueur(s) de respawn",
				dir, m_interactables.size() - before, markers);
		}
	}

	bool Engine::LoadCellTile(cells::CellAssets& assets, bool placeAllNow)
	{
		if (!m_vkDeviceContext.IsValid() || !m_pipeline || !assets.renderOk)
			return false;
		const cells::CellCoord cell = assets.cell;
		const std::string dir = cells::CellDirName(cell, m_activeCellMap);
		const auto t0 = std::chrono::steady_clock::now();

		// Configuration du terrain : config moteur + zone.json de la cellule (préparée
		// par le thread de travail), origine remplacée par le coin min de la cellule
		// dans le repère de RENDU.
		engine::core::Config& tcfg = assets.config;
		// Même origine que la heightmap CPU (collision) : GPU et CPU ne divergent jamais.
		const cells::CellPoint minCorner = TerrainMinCorner(m_cellHeights.get(), cell);
		tcfg.SetValue("terrain.origin_x", minCorner.x - m_renderFrame.OriginX());
		tcfg.SetValue("terrain.origin_z", minCorner.z - m_renderFrame.OriginZ());

		CellRenderTile tile;
		tile.cell = cell;
		tile.terrain = std::make_unique<engine::render::terrain::TerrainRenderer>();
		auto loadFnTerrain = [this](const char* p) { return LoadTerrainSpirvWords(p); };
		const bool terrainOk = tile.terrain->Init(
			m_vkDeviceContext.GetDevice(),
			m_vkDeviceContext.GetPhysicalDevice(),
			tcfg,
			tcfg.GetString("render.terrain.heightmap", "zones/" + dir + "/terrain_height.r16h"),
			tcfg.GetString("render.terrain.splatmap", ""),
			tcfg.GetString("render.terrain.grass_mask", ""),
			/*holeMask*/ std::string(),
			/*cliffs*/ std::vector<std::string>{},
			VK_FORMAT_R8G8B8A8_SRGB,
			VK_FORMAT_A2B10G10R10_UNORM_PACK32,
			VK_FORMAT_R8G8B8A8_UNORM,
			VK_FORMAT_R16G16_SFLOAT,
			VK_FORMAT_D32_SFLOAT,
			m_vkDeviceContext.GetGraphicsQueue(),
			m_vkDeviceContext.GetGraphicsQueueFamilyIndex(),
			loadFnTerrain,
			std::nullopt,
			&assets.terrain);
		if (!terrainOk)
		{
			LOG_WARN(Render, "[Cells] {} : terrain GPU indisponible", dir);
			tile.terrain.reset();
		}
		else
		{
			tile.terrain->SetMaxDrawDistance(m_cellTerrainDrawDistanceM);
		}

		// Décor instancié + bâtiments, en coordonnées LOCALES à la cellule.
		tile.surface = assets.surface; // SND.2 — sols pour les sons de pas
		// SND.4 — biomes pour les ambiances (absents d'un monde généré avant SND.4).
		tile.biomeGrid = assets.zoneOnly.GetString("audio.biome_grid", "");
		tile.biomeGridSize = static_cast<int>(assets.zoneOnly.GetInt("audio.biome_grid_size", 0));
		tile.scatter = std::make_unique<engine::world::scatter::ScatterField>();
		// v1.0.145 — silhouettes lointaines du bâti (grille large : vues de loin).
		tile.farProxy = std::make_unique<engine::world::scatter::ScatterField>(engine::world::scatter::kFarProxyGridM);
		tile.collider = std::make_unique<engine::gameplay::CompositeWorldCollider>(nullptr);
		tile.forestMask = assets.forestMask; // FORET.1 — forêt de remplissage (UpdateForestFiller)
		const cells::CellPoint center = cells::CellCenter(cell);
		// Boîte à outils (06/12/2026) — murs invisibles de la cellule (world.blockers).
		AppendCellBlockers(assets.zoneOnly, center.x, center.z, *tile.collider, dir, tile.blockerOutlines);
		// Pose des instances différée : par tranches sur les frames suivantes
		// (ContinueCellPlacement), ou tout de suite en chargement synchrone.
		if (assets.hasScatter || !assets.buildings.empty())
			tile.pending = std::make_unique<cells::CellAssets>(std::move(assets));
		LOG_INFO(Render, "[Cells] {} : terrain charge en {} ms (main thread), terrain={}",
			dir, std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count(),
			tile.terrain ? "oui" : "non");
		m_cellTiles.push_back(std::move(tile));
		if (placeAllNow)
			ContinueCellPlacement(/*unlimited*/ true);
		return true;
	}

	void Engine::ContinueCellPlacement(bool unlimited)
	{
		// Budget par frame : ~10 ms de pose sous lavapipe (20 000 instances de décor,
		// 150 bâtiments) ; une seule tuile avancée par frame.
		constexpr size_t kScatterPerFrame = 20000;
		constexpr size_t kBuildingsPerFrame = 150;
		for (CellRenderTile& tile : m_cellTiles)
		{
			if (!tile.pending)
				continue;
			cells::CellAssets& a = *tile.pending;
			const std::string dir = cells::CellDirName(tile.cell, m_activeCellMap);
			const cells::CellPoint center = cells::CellCenter(tile.cell);
			InstanceTarget target;
			target.field = tile.scatter.get();
			target.collider = tile.collider.get();
			target.farProxy = tile.farProxy.get();
			target.originX = center.x;
			target.originZ = center.z;
			target.ground = [this, center](float lx, float lz) {
				float h = 0.0f;
				(void)m_cellHeights->SampleGlobal(center.x + lx, center.z + lz, h);
				return h;
			};
			const size_t scatterTotal = a.hasScatter ? a.scatter.instances.size() : 0u;
			if (tile.scatterNext < scatterTotal)
			{
				const size_t n = unlimited ? scatterTotal - tile.scatterNext : kScatterPerFrame;
				(void)PlaceScatterFile(a.scatter, target, "instances/zone_" + dir + "/scatter.bin", tile.scatterNext, n);
				tile.scatterNext = std::min(scatterTotal, tile.scatterNext + n);
			}
			else if (tile.buildingNext < a.buildings.size())
			{
				const size_t n = unlimited ? a.buildings.size() - tile.buildingNext : kBuildingsPerFrame;
				(void)PlaceBuildings(a.buildings, a.buildingLibrary, target, "instances/zone_" + dir + "/buildings.bin",
					tile.buildingNext, n);
				tile.buildingNext = std::min(a.buildings.size(), tile.buildingNext + n);
			}
			if (tile.scatterNext >= scatterTotal && tile.buildingNext >= a.buildings.size())
			{
				LOG_INFO(Render, "[Cells] {} : decor={} instance(s), {} batiment(s) poses, {} silhouette(s) lointaine(s) ; collisions={} cyl / {} boites",
					dir, tile.scatter->Count(), a.buildings.size(), tile.farProxy ? tile.farProxy->Count() : 0u,
					tile.collider->CylinderCount(), tile.collider->BoxCount());
				tile.pending.reset();
			}
			if (!unlimited)
				break; // une tuile par frame
		}
	}

	void Engine::ApplyForestFillerSettings()
	{
		m_forestFillerEnabled = m_cfg.GetBool("world.forest.filler", true);
		// Par défaut : au-delà de la distance d'affichage des arbres du préréglage, plus
		// une marge pour que la lisière lointaine soit déjà là. Les arbres à billboard
		// restent visibles jusqu'à world.scatter.cull_billboard_m (horizon boisé) : la
		// forêt de remplissage est posée jusque-là.
		const double scale = m_viewDistance.scatterScale;
		const double cullLarge = m_cfg.GetDouble("world.scatter.cull_large_m", 150.0) * scale;
		const double cullTrees = std::max(cullLarge, m_cfg.GetDouble("world.scatter.cull_billboard_m", 0.0) * scale);
		const double radius = m_cfg.Has("world.forest.filler_radius_m")
			? m_cfg.GetDouble("world.forest.filler_radius_m", cullTrees + 30.0)
			: cullTrees + 30.0;
		m_forestFillerRadiusM = static_cast<float>(std::clamp(radius, 40.0, 1500.0));
		// Sous-bois (classe moyenne) : coupé à cull_medium_m, posé un peu au-delà seulement
		// (pas jusqu'à l'horizon des arbres : ~4 fois moins d'instances).
		const double cullMedium = m_cfg.GetDouble("world.scatter.cull_medium_m", 80.0) * scale;
		m_forestFillerUnderRadiusM = static_cast<float>(std::clamp(
			m_cfg.GetDouble("world.forest.under_radius_m", cullMedium + 30.0), 20.0, static_cast<double>(m_forestFillerRadiusM)));
		m_forestFillerStepM = static_cast<float>(std::clamp(m_cfg.GetDouble("world.forest.rebuild_step_m", 24.0), 4.0, 200.0));
		// Rayon ou activation changés : tout est reconstruit au prochain passage.
		for (CellRenderTile& tile : m_cellTiles)
			tile.fillerCenterX = tile.fillerCenterZ = std::numeric_limits<double>::quiet_NaN();
		LOG_INFO(Core, "[Forest] remplissage {} : rayon {:.0f} m (sous-bois {:.0f} m), reconstruction tous les {:.0f} m",
			m_forestFillerEnabled ? "actif" : "desactive", m_forestFillerRadiusM, m_forestFillerUnderRadiusM, m_forestFillerStepM);
	}

	void Engine::UpdateForestFiller(double globalX, double globalZ)
	{
		if (!m_cellHeights)
			return;
		bool collidersChanged = false;
		for (CellRenderTile& tile : m_cellTiles)
		{
			const bool wanted = m_forestFillerEnabled && tile.forestMask && !tile.forestMask->Empty()
				&& cells::DistanceToCell(tile.cell, globalX, globalZ) <= m_forestFillerRadiusM;
			if (!wanted)
			{
				if (tile.filler || tile.fillerCollider)
				{
					tile.filler.reset();
					tile.fillerCollider.reset();
					collidersChanged = true;
				}
				tile.fillerCenterX = tile.fillerCenterZ = std::numeric_limits<double>::quiet_NaN();
				continue;
			}
			// Reconstruction seulement après un déplacement suffisant (NaN = jamais).
			const double dx = globalX - tile.fillerCenterX, dz = globalZ - tile.fillerCenterZ;
			if (!std::isnan(tile.fillerCenterX) && dx * dx + dz * dz < static_cast<double>(m_forestFillerStepM) * m_forestFillerStepM)
				continue;
			engine::world::instances::ForestFillerParams params;
			params.radiusM = m_forestFillerRadiusM;
			params.underRadiusM = m_forestFillerUnderRadiusM;
			engine::world::instances::ScatterFile file;
			const std::function<double(double, double)> altitude = [this](double x, double z) {
				float h = 0.0f;
				(void)m_cellHeights->SampleGlobal(x, z, h);
				return static_cast<double>(h);
			};
			engine::world::instances::GenerateForestFiller(*tile.forestMask, globalX, globalZ, params, altitude, file);
			auto field = std::make_unique<engine::world::scatter::ScatterField>();
			auto collider = std::make_unique<engine::gameplay::CompositeWorldCollider>(nullptr);
			const cells::CellPoint center = cells::CellCenter(tile.cell);
			InstanceTarget target;
			target.field = field.get();
			target.collider = collider.get();
			target.originX = center.x;
			target.originZ = center.z;
			target.ground = [this, center](float lx, float lz) {
				float h = 0.0f;
				(void)m_cellHeights->SampleGlobal(center.x + lx, center.z + lz, h);
				return h;
			};
			(void)PlaceScatterFile(file, target, "foret de remplissage " + cells::CellDirName(tile.cell, m_activeCellMap));
			tile.filler = std::move(field);
			tile.fillerCollider = std::move(collider);
			tile.fillerCenterX = globalX;
			tile.fillerCenterZ = globalZ;
			collidersChanged = true;
			if ((m_cellFrameCounter % 600u) == 0u)
				LOG_DEBUG(Render, "[Forest] {} : {} instance(s) de remplissage, {} tronc(s)",
					cells::CellDirName(tile.cell, m_activeCellMap), tile.filler->Count(), tile.fillerCollider->CylinderCount());
		}
		if (collidersChanged)
			RefreshCellOffsets();
	}

	void Engine::RetireCellTile(size_t index)
	{
		if (index >= m_cellTiles.size())
			return;
		LOG_INFO(Render, "[Cells] {} dechargee", cells::CellDirName(m_cellTiles[index].cell, m_activeCellMap));
		RetiredCellTile retired;
		retired.tile = std::move(m_cellTiles[index]);
		retired.retiredAtFrame = m_cellFrameCounter;
		m_retiredCellTiles.push_back(std::move(retired));
		m_cellTiles.erase(m_cellTiles.begin() + static_cast<std::ptrdiff_t>(index));
	}

	void Engine::DestroyRetiredCellTiles(bool all)
	{
		if (m_retiredCellTiles.empty())
			return;
		VkDevice device = m_vkDeviceContext.IsValid() ? m_vkDeviceContext.GetDevice() : VK_NULL_HANDLE;
		bool waited = false;
		for (size_t i = 0; i < m_retiredCellTiles.size();)
		{
			RetiredCellTile& r = m_retiredCellTiles[i];
			if (!all && m_cellFrameCounter < r.retiredAtFrame + kRetiredTileDelayFrames)
			{
				++i;
				continue;
			}
			// Le compteur suit les mises à jour, pas les frames présentées : on attend
			// explicitement le GPU (rare : un déchargement de cellule) avant de détruire.
			if (!waited && device != VK_NULL_HANDLE)
			{
				vkDeviceWaitIdle(device);
				waited = true;
			}
			if (r.tile.terrain && device != VK_NULL_HANDLE)
				r.tile.terrain->Destroy(device);
			m_retiredCellTiles.erase(m_retiredCellTiles.begin() + static_cast<std::ptrdiff_t>(i));
		}
	}

	void Engine::RefreshCellOffsets()
	{
		std::vector<engine::gameplay::CellWorldCollider::CellEntry> entries;
		entries.reserve(m_cellTiles.size());
		for (CellRenderTile& tile : m_cellTiles)
		{
			const cells::CellPoint center = m_renderFrame.CellCenterRender(tile.cell);
			if (tile.terrain)
			{
				const cells::CellPoint minCorner = TerrainMinCorner(m_cellHeights.get(), tile.cell);
				tile.terrain->SetTerrainOrigin(
					static_cast<float>(minCorner.x - m_renderFrame.OriginX()),
					static_cast<float>(minCorner.z - m_renderFrame.OriginZ()));
				// Pavage des sols en coordonnées globales (raccord entre cellules, pas de saut au rebase).
				tile.terrain->SetTextureWorldOrigin(m_renderFrame.OriginX(), m_renderFrame.OriginZ());
			}
			entries.push_back({ tile.collider.get(), static_cast<float>(center.x), static_cast<float>(center.z) });
			if (tile.fillerCollider) // FORET.1 — troncs de la forêt de remplissage
				entries.push_back({ tile.fillerCollider.get(), static_cast<float>(center.x), static_cast<float>(center.z) });
		}
		m_cellCollider.SetCells(std::move(entries));
	}

	void Engine::RebaseRenderOrigin(cells::CellCoord newOrigin)
	{
		const cells::CellPoint d = m_renderFrame.RebaseDelta(newOrigin);
		const float dx = static_cast<float>(d.x);
		const float dz = static_cast<float>(d.z);
		LOG_INFO(Core, "[Cells] Origine de rendu : {} -> {} (decalage {:.0f}, {:.0f} m)",
			cells::LoreCellId(m_renderFrame.OriginCell()), cells::LoreCellId(newOrigin), dx, dz);
		m_renderFrame.SetOriginCell(newOrigin);
		m_uiModelBinding.SetWorldOrigin(m_renderFrame.OriginX(), m_renderFrame.OriginZ());
		m_questPoiTable.SetOrigin(m_renderFrame.OriginX(), m_renderFrame.OriginZ());

		// Joueur, caméra, dernière position synchronisée.
		m_characterController.Translate(dx, dz);
		{
			engine::math::Vec3 target = m_orbitalCameraController.GetTargetPosition();
			target.x += dx;
			target.z += dz;
			m_orbitalCameraController.SetTargetPosition(target);
		}
		m_lastSyncedPosition.x += dx;
		m_lastSyncedPosition.z += dz;

		// Entités distantes lissées (les positions du modèle UI sont décalées par SetWorldOrigin).
		for (auto& [id, smoothed] : m_remoteSmoothed)
		{
			(void)id;
			smoothed.x += dx;
			smoothed.z += dz;
		}

		// Interactibles, leurs props (matrice décalée, pas de rechargement) et
		// collisions, coffre animé.
		for (InteractableEntity& e : m_interactables)
		{
			e.position.x += dx;
			e.position.z += dz;
		}
		m_chestPos.x += dx;
		m_chestPos.z += dz;
		TranslateStaticProps(dx, dz);
		for (RespawnMarker& m : m_respawnMarkers)
		{
			m.x += dx;
			m.z += dz;
		}
		// v1.0.118 — lumières et zones d'ambiance des cellules (repère de rendu).
		m_dynamicLights.TranslateZoneLights(dx, dz);
		for (AmbianceZone& az : m_ambianceZones)
		{
			az.x += dx;
			az.z += dz;
		}
		// 06/12/2026 — vortex de portail.
		for (PortalVortex& v : m_portalVortices)
		{
			v.x += dx;
			v.z += dz;
		}
		for (SmokeColumn& sc : m_smokeColumns)
		{
			sc.x += dx;
			sc.z += dz;
		}
		for (FireSpot& fs : m_fireSpots)
		{
			fs.x += dx;
			fs.z += dz;
		}
		for (SignpostLabel& sp : m_signposts)
		{
			sp.x += dx;
			sp.z += dz;
		}

		// Eau (scène reconstruite depuis les positions globales), terrains et collisions.
		// Le buffer d'eau est réécrit : la frame précédente ne doit plus le lire
		// (rebase rare : un changement de cellule).
		if (m_vkDeviceContext.IsValid())
			vkDeviceWaitIdle(m_vkDeviceContext.GetDevice());
		RebuildCellWater();
		RefreshCellOffsets();
		// Les vecteurs de mouvement de cette frame compareraient deux repères
		// différents (~10 km) : historique TAA invalidé.
		m_taaHistoryInvalid = true;
	}

	void Engine::AppendCellLightsAndAmbiance(const engine::core::Config& cfg, uint32_t zoneId)
	{
		// Torches (générateur v1.0.107) : world.point_lights.<i>.{x, y, z, radius, intensity,
		// color_r/g/b, type, auto_night_light}, positions GLOBALES.
		std::vector<engine::render::PointLightDefinition> lights;
		const int lightCount = static_cast<int>(cfg.GetInt("world.point_lights.count", 0));
		for (int i = 0; i < lightCount; ++i)
		{
			const std::string b = "world.point_lights." + std::to_string(i) + ".";
			if (!cfg.Has(b + "x"))
				break;
			engine::render::PointLightDefinition d{};
			d.id = cfg.GetString(b + "id", "zone_light_" + std::to_string(i));
			const std::string type = cfg.GetString(b + "type", "torch");
			d.type = (type == "window") ? engine::render::DynamicLightType::Window
				: (type == "streetlamp") ? engine::render::DynamicLightType::Streetlamp
				: engine::render::DynamicLightType::Torch;
			d.position[0] = m_renderFrame.ToRenderX(cfg.GetDouble(b + "x", 0.0));
			d.position[1] = static_cast<float>(cfg.GetDouble(b + "y", 0.0));
			d.position[2] = m_renderFrame.ToRenderZ(cfg.GetDouble(b + "z", 0.0));
			d.radius = static_cast<float>(std::clamp(cfg.GetDouble(b + "radius", 8.0), 0.5, 200.0));
			d.baseIntensity = static_cast<float>(std::clamp(cfg.GetDouble(b + "intensity", 2.0), 0.0, 100.0));
			d.color[0] = static_cast<float>(std::clamp(cfg.GetDouble(b + "color_r", 1.0), 0.0, 1.0));
			d.color[1] = static_cast<float>(std::clamp(cfg.GetDouble(b + "color_g", 0.85), 0.0, 1.0));
			d.color[2] = static_cast<float>(std::clamp(cfg.GetDouble(b + "color_b", 0.4), 0.0, 1.0));
			d.autoNightLight = cfg.GetBool(b + "auto_night_light", false);
			// Playtest ORA-40 : une lumière « fire » (bûcher) éclaire comme une torche et
			// porte en plus une flamme dessinée. Playtest LUM-01 (20/12/2026) : petites flammes
			// des localités (braseros, chaudrons, torches, lanternes), mêmes échelles que le
			// générateur (tools/world_gen/lib/Lighting.cpp).
			const float flameScale = (type == "fire") ? 1.0f
				: (type == "fire_small") ? 0.35f
				: (type == "torch_flame") ? 0.18f
				: (type == "lantern") ? 0.08f : 0.0f;
			if (flameScale > 0.0f)
				m_fireSpots.push_back(FireSpot{ d.position[0], d.position[1], d.position[2], d.autoNightLight, flameScale });
			// Conditions lunaires (12/12/2026) : allumée pendant cette phase du cycle des portes.
			const int64_t lunar = cfg.GetInt(b + "lunar_phase", -1);
			d.lunarPhase = (lunar >= 0 && lunar <= 7) ? static_cast<int8_t>(lunar) : int8_t{ -1 };
			lights.push_back(std::move(d));
		}
		m_dynamicLights.AddZoneLights(zoneId, lights);

		// Playtest PAN-01 (20/12/2026) — poteaux indicateurs : world.signposts.<i>.{x, y, z,
		// arrows.<j>.{name, dx, dz, distance}}, positions GLOBALES.
		const int postCount = static_cast<int>(cfg.GetInt("world.signposts.count", 0));
		for (int i = 0; i < postCount; ++i)
		{
			const std::string b = "world.signposts." + std::to_string(i) + ".";
			if (!cfg.Has(b + "x"))
				break;
			SignpostLabel sp{};
			sp.x = m_renderFrame.ToRenderX(cfg.GetDouble(b + "x", 0.0));
			sp.y = static_cast<float>(cfg.GetDouble(b + "y", 0.0));
			sp.z = m_renderFrame.ToRenderZ(cfg.GetDouble(b + "z", 0.0));
			const int arrowCount = static_cast<int>(cfg.GetInt(b + "arrows.count", 0));
			for (int a = 0; a < arrowCount && a < 6; ++a)
			{
				const std::string ab = b + "arrows." + std::to_string(a) + ".";
				const std::string name = cfg.GetString(ab + "name", "");
				if (name.empty())
					continue;
				const double distM = cfg.GetDouble(ab + "distance", 0.0);
				char dist[32];
				if (distM >= 1000.0)
				{
					// Virgule décimale française (« 8,7 km »).
					std::snprintf(dist, sizeof(dist), "%.1f km", distM / 1000.0);
					for (char* c = dist; *c; ++c) if (*c == '.') *c = ',';
				}
				else
					std::snprintf(dist, sizeof(dist), "%.0f m", distM);
				SignpostLabel::Arrow arrow;
				arrow.text = name + " \xC2\xB7 " + dist;
				const float dx = static_cast<float>(cfg.GetDouble(ab + "dx", 1.0));
				const float dz = static_cast<float>(cfg.GetDouble(ab + "dz", 0.0));
				const float len = std::sqrt(dx * dx + dz * dz);
				arrow.dx = len > 1e-4f ? dx / len : 1.0f;
				arrow.dz = len > 1e-4f ? dz / len : 0.0f;
				sp.arrows.push_back(std::move(arrow));
			}
			if (!sp.arrows.empty())
				m_signposts.push_back(std::move(sp));
		}

		// Fond sombre (générateur v1.0.107) : world.ambiance_zones.<i>.{x, z, radius_m,
		// floor_y, top_y, darkness}, positions GLOBALES.
		const int zoneCount = static_cast<int>(cfg.GetInt("world.ambiance_zones.count", 0));
		for (int i = 0; i < zoneCount; ++i)
		{
			const std::string b = "world.ambiance_zones." + std::to_string(i) + ".";
			if (!cfg.Has(b + "x"))
				break;
			AmbianceZone az{};
			az.zoneId = zoneId;
			az.x = m_renderFrame.ToRenderX(cfg.GetDouble(b + "x", 0.0));
			az.z = m_renderFrame.ToRenderZ(cfg.GetDouble(b + "z", 0.0));
			az.radiusM = static_cast<float>(std::max(0.0, cfg.GetDouble(b + "radius_m", 0.0)));
			az.floorY = static_cast<float>(cfg.GetDouble(b + "floor_y", -1.0e6));
			az.topY = static_cast<float>(cfg.GetDouble(b + "top_y", 1.0e6));
			az.darkness = static_cast<float>(std::clamp(cfg.GetDouble(b + "darkness", 0.0), 0.0, 1.0));
			if (az.radiusM > 0.0f && az.topY > az.floorY && az.darkness > 0.0f)
				m_ambianceZones.push_back(az);
		}
		if (!lights.empty() || zoneCount > 0)
			LOG_INFO(Render, "[Cells] zone {} : {} lumiere(s), {} zone(s) d'ambiance", zoneId, lights.size(), zoneCount);
	}

	void Engine::AppendCellBlockers(const engine::core::Config& cfg, double centerX, double centerZ,
		engine::gameplay::CompositeWorldCollider& collider, const std::string& cellName,
		std::vector<BlockerOutline>& outlines) const
	{
		// Générateur (boîte à outils, 06/12/2026) : world.blockers.<i>.{x, z, axis_x, axis_z,
		// half_along, half_thick, y, height}, positions GLOBALES. Le collisionneur d'une
		// cellule est en coordonnées LOCALES (centre de la cellule retranché).
		const int count = static_cast<int>(cfg.GetInt("world.blockers.count", 0));
		int added = 0;
		for (int i = 0; i < count; ++i)
		{
			const std::string b = "world.blockers." + std::to_string(i) + ".";
			if (!cfg.Has(b + "x"))
				break;
			const float halfAlong = static_cast<float>(cfg.GetDouble(b + "half_along", 0.0));
			const float halfThick = static_cast<float>(cfg.GetDouble(b + "half_thick", 0.0));
			const float height = static_cast<float>(cfg.GetDouble(b + "height", 0.0));
			float ax = static_cast<float>(cfg.GetDouble(b + "axis_x", 1.0));
			float az = static_cast<float>(cfg.GetDouble(b + "axis_z", 0.0));
			const float len = std::sqrt(ax * ax + az * az);
			// Entrée invalide (dimension nulle, axe nul) : ignorée, les suivantes restent lues.
			if (halfAlong <= 0.0f || halfThick <= 0.0f || height <= 0.0f || len < 1.0e-4f)
				continue;
			ax /= len;
			az /= len;
			engine::gameplay::PropBox box;
			box.cx = static_cast<float>(cfg.GetDouble(b + "x", 0.0) - centerX);
			box.cz = static_cast<float>(cfg.GetDouble(b + "z", 0.0) - centerZ);
			box.halfX = halfAlong;
			box.halfZ = halfThick;
			box.axisX = engine::math::Vec3{ ax, 0.0f, az };
			box.axisZ = engine::math::Vec3{ -az, 0.0f, ax };
			box.loY = static_cast<float>(cfg.GetDouble(b + "y", 0.0));
			box.hiY = box.loY + height;
			box.wall = true; // barrière latérale pure : pas de dessus marchable
			collider.AddBox(box);
			BlockerOutline outline;
			outline.gx = cfg.GetDouble(b + "x", 0.0);
			outline.gz = cfg.GetDouble(b + "z", 0.0);
			outline.axisX = ax; outline.axisZ = az;
			outline.halfAlong = halfAlong; outline.halfThick = halfThick;
			outline.loY = box.loY; outline.hiY = box.hiY;
			outlines.push_back(outline);
			++added;
		}
		if (added > 0)
			LOG_INFO(Render, "[Cells] {} : {} bloqueur(s) invisible(s)", cellName, added);
	}

	void Engine::AppendCellVortices(const engine::core::Config& cfg, uint32_t zoneId)
	{
		// Générateur 06/12/2026 : world.vortices.<i>.{x, y, z, yaw_deg, radius_m, kind,
		// requires.{count, <j>}}, positions GLOBALES ; v1.0.149 : kind « voyage » (vert) et
		// free_factions.{count, <j>} ; 09/12/2026 : requires_mechanism (vortex caché tant que
		// cet objet à deux états est fermé).
		const int count = static_cast<int>(cfg.GetInt("world.vortices.count", 0));
		int added = 0;
		for (int i = 0; i < count; ++i)
		{
			const std::string b = "world.vortices." + std::to_string(i) + ".";
			if (!cfg.Has(b + "x"))
				break;
			PortalVortex v{};
			v.zoneId = zoneId;
			v.x = m_renderFrame.ToRenderX(cfg.GetDouble(b + "x", 0.0));
			v.groundY = static_cast<float>(cfg.GetDouble(b + "y", 0.0));
			v.z = m_renderFrame.ToRenderZ(cfg.GetDouble(b + "z", 0.0));
			v.yawRad = static_cast<float>(cfg.GetDouble(b + "yaw_deg", 0.0) * 3.14159265358979 / 180.0);
			v.radius = static_cast<float>(std::clamp(cfg.GetDouble(b + "radius_m", 2.5), 0.5, 20.0));
			const std::string kind = cfg.GetString(b + "kind", "quest");
			v.kind = kind == "raid" ? uint8_t{ 1 } : (kind == "voyage" ? uint8_t{ 2 } : uint8_t{ 0 });
			// v1.0.149 — factions toujours admises (free_factions.{count, <j>}).
			const int ff = static_cast<int>(cfg.GetInt(b + "free_factions.count", 0));
			for (int j = 0; j < ff; ++j)
			{
				std::string f = cfg.GetString(b + "free_factions." + std::to_string(j), "");
				if (!f.empty())
					v.freeFactions.push_back(std::move(f));
			}
			const int rq = static_cast<int>(cfg.GetInt(b + "requires.count", 0));
			for (int j = 0; j < rq; ++j)
			{
				std::string q = cfg.GetString(b + "requires." + std::to_string(j), "");
				if (!q.empty())
					v.requiredQuests.push_back(std::move(q));
			}
			v.requiredMechanism = cfg.GetString(b + "requires_mechanism", "");
			// Conditions lunaires (12/12/2026) : lunar_phases.{count, <j>}, phases 0..7.
			const int lp = static_cast<int>(cfg.GetInt(b + "lunar_phases.count", 0));
			for (int j = 0; j < lp && j < 8; ++j)
			{
				const int64_t ph = cfg.GetInt(b + "lunar_phases." + std::to_string(j), -1);
				if (ph >= 0 && ph <= 7)
					v.lunarPhases.push_back(static_cast<uint8_t>(ph));
			}
			m_portalVortices.push_back(std::move(v));
			++added;
		}
		if (added > 0)
			LOG_INFO(Render, "[Cells] zone {} : {} vortex de portail", zoneId, added);
	}

	void Engine::UpdatePortalVortices(float dtSeconds, RenderState& out,
		std::vector<engine::render::ActivePointLight>& lights)
	{
		out.vortices.clear();
		AppendSmokeColumnDraws(out); // playtest du 17/12/2026 : fumée du puits de l'Oracle
		AppendFireDraws(out);        // playtest ORA-40 du 18/12/2026 : flammes des bûchers
		AppendHealFxDraws(out);      // playtest FX-01 du 20/12/2026 : halo de soin
		if (m_portalVortices.empty())
			return;
		// Quêtes du joueur : acceptée (2), prête à rendre (3) ou terminée (4) — même règle que
		// DoorPassages::ConditionsMet côté shard (src/shardd/world/DoorPassages.cpp).
		const std::vector<engine::client::UIQuestEntry>& quests = m_uiModelBinding.GetModel().quests;
		auto questOk = [&quests](const std::string& id) {
			for (const engine::client::UIQuestEntry& q : quests)
				if (q.questId == id)
					return q.status >= 2u && q.status <= 4u;
			return false;
		};
		constexpr float kDrawRangeM = 200.0f;
		constexpr float kFadePerSecond = 1.2f; // ≈ 0,8 s pour passer de terne à vif
		const float camX = out.camera.position.x, camY = out.camera.position.y, camZ = out.camera.position.z;
		// 09/12/2026 — objets à deux états ouverts (présents dans la table = ouverts, même
		// lecture que Engine::SyncMechanismVisuals).
		const std::unordered_map<std::string, bool>& mechanismOpen = m_uiModelBinding.GetModel().mechanismOpen;
		const uint8_t lunarPhase = CurrentLunarCyclePhase(); // 12/12/2026 — conditions lunaires
		for (PortalVortex& v : m_portalVortices)
		{
			// Passage commandé par un mécanisme encore fermé : aucun vortex (ni disque, ni lumière).
			if (!v.requiredMechanism.empty() && mechanismOpen.find(v.requiredMechanism) == mechanismOpen.end())
			{
				v.glow = -1.0f; // réapparaîtra sans fondu parasite depuis un ancien état
				continue;
			}
			bool lit = true;
			for (const std::string& q : v.requiredQuests)
				lit = lit && questOk(q);
			// Conditions lunaires (12/12/2026) : terne hors de ses phases (même règle que
			// DoorPassages::LunarAllows côté shard ; phase inconnue = terne).
			if (!v.lunarPhases.empty())
				lit = lit && std::find(v.lunarPhases.begin(), v.lunarPhases.end(), lunarPhase) != v.lunarPhases.end();
			// v1.0.149 — une faction admise d'office allume le vortex (même règle que
			// PortalNetwork::ConditionsMet côté shard). Sans quête exigée, une liste de
			// factions réserve le passage à ces factions.
			if (!v.freeFactions.empty())
			{
				bool freeFaction = false;
				for (const std::string& f : v.freeFactions)
					freeFaction = freeFaction || (!m_localFactionId.empty() && f == m_localFactionId);
				lit = freeFaction || (lit && !v.requiredQuests.empty());
			}
			const float target = lit ? 1.0f : 0.0f;
			if (v.glow < 0.0f)
				v.glow = target; // première évaluation : pas de fondu au chargement
			else
				v.glow = target > v.glow ? std::min(target, v.glow + kFadePerSecond * dtSeconds)
					: std::max(target, v.glow - kFadePerSecond * dtSeconds);

			const float cy = v.groundY + v.radius + 0.15f;
			const float dx = v.x - camX, dy = cy - camY, dz = v.z - camZ;
			if (dx * dx + dy * dy + dz * dz > kDrawRangeM * kDrawRangeM)
				continue;
			engine::render::VortexDraw d{};
			d.center[0] = v.x; d.center[1] = cy; d.center[2] = v.z;
			d.radius = v.radius;
			// Axe X local tourné de yaw (convention Mat4::RotateY) : le disque fait face à ±Z local.
			d.right[0] = std::cos(v.yawRad); d.right[1] = 0.0f; d.right[2] = -std::sin(v.yawRad);
			d.groundY = v.groundY;
			engine::render::VortexKindColor(v.kind, d.color);
			d.glow = v.glow;
			out.vortices.push_back(d);

			// Lumière du vortex : éclaire le sol, la porte et les joueurs qui approchent.
			engine::render::ActivePointLight l{};
			l.position[0] = v.x; l.position[1] = cy; l.position[2] = v.z;
			l.radius = v.radius * 5.0f;
			l.color[0] = d.color[0]; l.color[1] = d.color[1]; l.color[2] = d.color[2];
			l.intensity = 0.5f + 3.5f * v.glow;
			lights.push_back(l);
		}
	}

	void Engine::AppendSmokeColumnDraws(RenderState& out) const
	{
		// Trois couches par colonne : cœur dense et étroit, volutes moyennes, voile large et léger.
		// Pied à 18 m sous le dallage (dans le puits : la fumée sort du trou), sommet 30 m plus haut
		// que le dais ; tournées vers la caméra (axe droit horizontal).
		struct Layer { float halfWidth, height, density, timeOffset, lateral; };
		static constexpr Layer kLayers[] = {
			{ 7.0f, 46.0f, 0.80f, 0.0f, 0.0f },
			{ 11.0f, 52.0f, 0.55f, 17.3f, 1.2f },
			{ 16.0f, 58.0f, 0.32f, 41.7f, -1.5f },
		};
		constexpr float kDrawRangeM = 400.0f;
		constexpr float kWellDepthM = 60.0f;  // Oracle.cpp kWellDepth (fond du mesh sous le dallage)
		constexpr float kBaseBelowFloorM = 18.0f;
		const float camX = out.camera.position.x, camY = out.camera.position.y, camZ = out.camera.position.z;
		for (const SmokeColumn& sc : m_smokeColumns)
		{
			// NPK-06 (25/12/2026) : les Grands Vents — trois voiles pâles et rapides qui montent autour
			// du monolithe, légers (on voit l'autel au travers).
			static constexpr Layer kWindLayers[] = {
				{ 5.0f, 24.0f, 0.42f, 3.1f, 1.6f },
				{ 8.0f, 30.0f, 0.30f, 23.7f, -2.4f },
				{ 12.0f, 36.0f, 0.20f, 47.9f, 3.0f },
			};
			const float baseY = sc.wind ? sc.baseY - 1.0f : sc.baseY + kWellDepthM - kBaseBelowFloorM;
			const float dx = sc.x - camX, dz = sc.z - camZ, dy = baseY + 20.0f - camY;
			if (dx * dx + dy * dy + dz * dz > kDrawRangeM * kDrawRangeM)
				continue;
			// Axe droit de la caméra vue depuis la colonne (horizontal) ; caméra à la verticale : X.
			const float len = std::sqrt(dx * dx + dz * dz);
			const float rx = len > 1e-3f ? -dz / len : 1.0f;
			const float rz = len > 1e-3f ? dx / len : 0.0f;
			for (const Layer& layer : sc.wind ? kWindLayers : kLayers)
			{
				engine::render::VortexDraw d{};
				d.mode = 2u;
				d.center[0] = sc.x + rx * layer.lateral;
				d.center[1] = baseY;
				d.center[2] = sc.z + rz * layer.lateral;
				d.radius = layer.halfWidth;
				d.height = layer.height;
				d.right[0] = rx; d.right[1] = 0.0f; d.right[2] = rz;
				// Bleu fumée (lueur du puits, playtest du 18/12/2026 : plus bleu, moins blanc) ;
				// HDR modéré, la salle est sombre.
				d.color[0] = sc.wind ? 0.62f : 0.40f; d.color[1] = sc.wind ? 0.80f : 0.55f; d.color[2] = sc.wind ? 1.00f : 0.80f;
				d.glow = layer.density;
				d.timeOffset = layer.timeOffset;
				out.vortices.push_back(d);
			}
		}
	}

	const engine::crafting::RecipeInfo* Engine::CookableNearFire(const engine::math::Vec3& position) const
	{
		constexpr float kReachM = 3.5f, kHeightM = 3.0f, kMinFlameScale = 0.3f;
		const engine::crafting::RecipeInfo* dish = nullptr;
		const auto& bag = m_uiModelBinding.GetModel().inventory;
		for (const engine::crafting::RecipeInfo* recipe : m_professionCatalog.RecipesOf(engine::crafting::kCommonCookingKey))
		{
			bool ready = !recipe->ingredients.empty();
			for (const engine::crafting::RecipeIngredientInfo& need : recipe->ingredients)
			{
				uint32_t have = 0;
				for (const engine::server::ItemStack& stack : bag)
					if (stack.itemId == need.itemId) have += stack.quantity;
				ready = ready && have >= need.quantity;
			}
			if (ready) { dish = recipe; break; }
		}
		if (dish == nullptr)
			return nullptr;
		const float hour = m_dayNight.GetState().timeOfDay;
		const bool night = hour >= 18.0f || hour < 6.0f; // même règle que AppendFireDraws
		for (const FireSpot& fire : m_fireSpots)
		{
			if (fire.scale < kMinFlameScale || (fire.autoNight && !night))
				continue;
			const float dx = fire.x - position.x, dz = fire.z - position.z;
			if (dx * dx + dz * dz <= kReachM * kReachM && std::fabs(fire.y - position.y) <= kHeightM)
				return dish;
		}
		return nullptr;
	}

	void Engine::AppendFireDraws(RenderState& out) const
	{
		if (m_fireSpots.empty())
			return;
		// Même règle horaire que les lumières « auto_night_light » (DynamicLightSystem : 18 h – 6 h).
		const float hour = m_dayNight.GetState().timeOfDay;
		const bool night = hour >= 18.0f || hour < 6.0f;
		// Playtest ORA-40 (19/12/2026) : à 150 m, les bûchers du camp (anneau autour du rocher)
		// n'apparaissaient presque jamais ; une flamme se voit de loin la nuit → 400 m.
		// Playtest LUM-01 (20/12/2026) : les petites flammes des localités (torches, braseros)
		// se voient moins loin (portée proportionnelle à la taille, 120 m au moins) et seules les
		// 96 plus proches sont dessinées (une ville en compte plusieurs centaines).
		constexpr float kDrawRangeM = 400.0f;
		constexpr size_t kMaxSpots = 96;
		const float camX = out.camera.position.x, camY = out.camera.position.y, camZ = out.camera.position.z;
		std::vector<std::pair<float, size_t>> visible;
		visible.reserve(std::min<size_t>(m_fireSpots.size(), 512));
		for (size_t i = 0; i < m_fireSpots.size(); ++i)
		{
			const FireSpot& fs = m_fireSpots[i];
			if (fs.autoNight && !night)
				continue;
			const float dx = fs.x - camX, dy = fs.y - camY, dz = fs.z - camZ;
			const float d2 = dx * dx + dy * dy + dz * dz;
			const float range = std::max(120.0f, kDrawRangeM * std::min(1.0f, fs.scale * 2.0f));
			if (d2 > range * range)
				continue;
			visible.emplace_back(d2, i);
		}
		if (visible.size() > kMaxSpots)
		{
			std::nth_element(visible.begin(), visible.begin() + static_cast<std::ptrdiff_t>(kMaxSpots), visible.end());
			visible.resize(kMaxSpots);
		}
		for (const auto& [d2, i] : visible)
		{
			(void)d2;
			const FireSpot& fs = m_fireSpots[i];
			const float dx = fs.x - camX, dz = fs.z - camZ;
			const float len = std::sqrt(dx * dx + dz * dz);
			const float rx = len > 1e-3f ? -dz / len : 1.0f;
			const float rz = len > 1e-3f ? dx / len : 0.0f;
			// Deux couches : flamme principale et langue secondaire décalée ; pied au niveau des
			// bûches (lumière posée 1,1 m au-dessus du sol). Décalage temporel propre à chaque foyer.
			struct Layer { float halfWidth, height, glow, lateral, timeOffset; };
			// 19/12/2026 : flammes agrandies (bûcher de camp, ≈ 2,4 m) et plus lumineuses.
			static constexpr Layer kLayers[] = {
				{ 0.80f, 2.4f, 2.8f, 0.0f, 0.0f },
				{ 0.55f, 1.7f, 2.2f, 0.35f, 3.1f },
			};
			const bool bonfire = fs.scale >= 0.99f;
			// Pied de la flamme : 1,05 m sous la lumière d'un bûcher ; 40 % de la hauteur sinon.
			const float baseY = bonfire ? fs.y - 1.05f : fs.y - 0.4f * kLayers[0].height * fs.scale;
			// Une petite flamme (torche, lanterne) n'a qu'une couche.
			const size_t layerCount = fs.scale < 0.3f ? 1u : 2u;
			for (size_t l = 0; l < layerCount; ++l)
			{
				const Layer& layer = kLayers[l];
				engine::render::VortexDraw d{};
				d.mode = 3u;
				d.center[0] = fs.x + rx * layer.lateral * fs.scale;
				d.center[1] = baseY;
				d.center[2] = fs.z + rz * layer.lateral * fs.scale;
				d.radius = layer.halfWidth * fs.scale;
				d.height = layer.height * fs.scale;
				d.right[0] = rx; d.right[1] = 0.0f; d.right[2] = rz;
				d.color[0] = 1.0f; d.color[1] = 0.42f; d.color[2] = 0.10f;
				d.glow = layer.glow;
				d.timeOffset = layer.timeOffset + 7.3f * static_cast<float>(i % 13u);
				out.vortices.push_back(d);
			}
		}
	}

	void Engine::AppendHealFxDraws(RenderState& out) const
	{
		// Playtest FX-01 (20/12/2026, « il faudrait un effet visuel pour voir que la potion a
		// fonctionné ») : halo vert qui monte autour du personnage pendant 1,2 s après un soin
		// (VortexDraw mode 3 : la flamme additive du shader, teintée de vert, tournée vers la caméra).
		if (m_healFxStartSec < 0.0f)
			return;
		// FX-04 (22/12/2026, « à peine visible ») : 1,2 -> 2 s, halo plus large et plus haut, une
		// troisième couche, et une lueur verte (point light, Engine::Update) qui colore le sol.
		const float t = (engine::helpers::EngineNowSec() - m_healFxStartSec) / kHealFxDurationS;
		if (t < 0.0f || t > 1.0f)
			return;
		// Halo (mode 4) posé au sol, entièrement vert, dont les filets défilent vers le haut (FX-02,
		// 20/12/2026). Playtest FX-05 (25/12/2026, « l'effet ne s'affiche pas au niveau des pieds et
		// des mollets ») : la position du contrôleur est le CENTRE de la capsule (l'avatar est dessiné
		// 0,9 m plus bas, EngineInit) ; le halo partait donc des hanches. Il part des semelles.
		const engine::math::Vec3 p = m_characterController.GetPosition();
		constexpr float kCapsuleHalfHeightM = 0.9f;
		const float feetY = p.y - kCapsuleHalfHeightM;
		const float camX = out.camera.position.x, camZ = out.camera.position.z;
		const float dx = p.x - camX, dz = p.z - camZ;
		const float len = std::sqrt(dx * dx + dz * dz);
		const float rx = len > 1e-3f ? -dz / len : 1.0f;
		const float rz = len > 1e-3f ? dx / len : 0.0f;
		// Apparition rapide puis extinction douce.
		const float fade = std::min(1.0f, t * 6.0f) * (1.0f - t * t);
		struct Layer { float radius, height, glow, toCam; };
		static constexpr Layer kLayers[] = {
			// FX-03 (21/12/2026) : intensité ≤ 1 (le shader la borne), halo plus étroit.
			{ 0.95f, 2.6f, 1.0f, 0.45f },  // devant le corps (le corps ne le masque pas)
			{ 0.80f, 2.4f, 0.9f, -0.35f }, // derrière : enveloppe le personnage
			{ 1.25f, 1.2f, 0.8f, 0.60f },  // bas et large : nappe autour des pieds
		};
		const float tx = len > 1e-3f ? -dx / len : 0.0f, tz = len > 1e-3f ? -dz / len : 0.0f;
		for (const Layer& layer : kLayers)
		{
			engine::render::VortexDraw d{};
			d.mode = 4u;
			d.center[0] = p.x + tx * layer.toCam;
			d.center[1] = feetY;
			d.center[2] = p.z + tz * layer.toCam;
			d.radius = layer.radius;
			d.height = layer.height;
			d.right[0] = rx; d.right[1] = 0.0f; d.right[2] = rz;
			d.color[0] = 0.25f; d.color[1] = 1.0f; d.color[2] = 0.35f;
			d.glow = layer.glow * fade;
			d.timeOffset = layer.toCam * 7.0f;
			out.vortices.push_back(d);
		}
	}

	uint8_t Engine::CurrentLunarCyclePhase() const
	{
		// Conditions lunaires (12/12/2026) : phase 0..15 reçue du master (ou forcée par /sky moon)
		// ramenée au cycle des portes 0..7 ; inconnue tant que rien n'est arrivé.
		if (!m_lunarPhaseKnown)
			return engine::server::world::kLunarPhaseUnknown;
		return engine::server::world::LunarCalendar::ToCyclePhase(m_dayNight.GetState().moonPhase);
	}

	float Engine::AmbianceDarknessAt(float x, float y, float z) const
	{
		float best = 0.0f;
		for (const AmbianceZone& az : m_ambianceZones)
		{
			const float d = std::hypot(x - az.x, z - az.z);
			if (d >= az.radiusM || y <= az.floorY - 4.0f || y >= az.topY + 4.0f)
				continue;
			// Bord adouci : plein effet au cœur, nul au rayon (dernier quart) ; idem 4 m
			// au-dessus du haut et au-dessous du fond.
			const float edge = std::max(1.0f, 0.25f * az.radiusM);
			const float radial = std::clamp((az.radiusM - d) / edge, 0.0f, 1.0f);
			const float up = std::clamp((az.topY + 4.0f - y) / 4.0f, 0.0f, 1.0f);
			const float down = std::clamp((y - (az.floorY - 4.0f)) / 4.0f, 0.0f, 1.0f);
			best = std::max(best, az.darkness * radial * std::min(up, down));
		}
		return best;
	}

	const Engine::AmbianceZone* Engine::NearestAmbianceZone(float x, float y, float z) const
	{
		const AmbianceZone* best = nullptr;
		float bestGap = 300.0f;
		for (const AmbianceZone& az : m_ambianceZones)
		{
			// Écart au bord du cylindre (négatif ou nul à l'intérieur), vertical compris.
			const float radialGap = std::hypot(x - az.x, z - az.z) - az.radiusM;
			const float verticalGap = std::max({ az.floorY - y, y - az.topY, 0.0f });
			const float gap = std::max(radialGap, verticalGap);
			if (gap < bestGap)
			{
				bestGap = gap;
				best = &az;
			}
		}
		return best;
	}

	void Engine::AppendInteractableProps(size_t firstIndex)
	{
		if (!m_pipeline)
			return;
		const size_t propsBefore = m_props.size();
		for (size_t ii = firstIndex; ii < m_interactables.size(); ++ii)
		{
			const InteractableEntity& e = m_interactables[ii];
			// Un objet à deux états est construit plus bas (BuildMechanismProps), partie fixe comprise.
			if (e.meshPath.empty() || !e.mechanismId.empty())
				continue;
			// Coffre animé (pipeline skinné) : seulement son cylindre de collision.
			if (m_chestLoaded && static_cast<int>(ii) == m_chestInteractableIndex)
			{
				const float gy = m_terrainCollider.GroundHeightAt(e.position.x, e.position.z);
				m_worldCollider.AddCylinder(engine::gameplay::PropCylinder{
					e.position.x, e.position.z, 0.6f, gy, gy + 1.0f });
				continue;
			}
			// Playtest PNJ-01 (16/12/2026) : PNJ fixe à mesh de personnage → avatar animé
			// (RecordInteractableNpcs) ; ici seulement son cylindre de collision.
			if (std::string npcGender; IsSkinnedInteractableNpc(e, npcGender))
			{
				const float gy = m_terrainCollider.GroundHeightAt(e.position.x, e.position.z) + e.groundOffset;
				m_worldCollider.AddCylinder(engine::gameplay::PropCylinder{
					e.position.x, e.position.z, 0.45f, gy, gy + 1.8f });
				continue;
			}
			BuildPropFromMesh(e.meshPath, e.position.x, e.position.z, e.meshYawDeg,
				e.meshRotXDeg, e.meshScale, static_cast<int>(ii),
				/*solid*/ true, /*collisionRadius*/ 0.0f);
		}
		// Objets à deux états : un mécanisme peut n'avoir qu'une partie mobile (herse), donc
		// pas de mesh fixe ; ils sont construits à part, puis alignés sur l'état du shard.
		for (size_t ii = firstIndex; ii < m_interactables.size(); ++ii)
			if (!m_interactables[ii].mechanismId.empty())
				BuildMechanismProps(ii);
		SyncMechanismVisuals(firstIndex);
		LOG_INFO(Render, "[Cells] {} prop(s) interactif(s) ajoute(s) ({} au total)",
			m_props.size() - propsBefore, m_props.size());
	}

	void Engine::BuildMechanismProps(size_t index)
	{
		if (index >= m_interactables.size() || !m_pipeline)
			return;
		// Copie des réglages : BuildPropFromMesh ne touche pas m_interactables, mais on écrit
		// les indices de props dans l'interactible à la fin.
		const InteractableEntity e = m_interactables[index];
		const int ii = static_cast<int>(index);
		int closedProp = -1, openProp = -1;
		if (!e.meshPath.empty())
			BuildPropFromMesh(e.meshPath, e.position.x, e.position.z, e.meshYawDeg, e.meshRotXDeg, e.meshScale, ii,
				e.mechanismBaseSolid, /*collisionRadius*/ 0.0f);
		if (!e.mechanismMobileMesh.empty())
		{
			// Pose fermée : le mesh tel quel, origine au sol (même repère que la partie fixe).
			size_t before = m_props.size();
			BuildPropFromMesh(e.mechanismMobileMesh, e.position.x, e.position.z, e.meshYawDeg, e.meshRotXDeg, e.meshScale, ii,
				/*solid*/ false, 0.0f, /*snapToGround*/ false);
			if (m_props.size() > before)
				closedProp = static_cast<int>(m_props.size() - 1);
			// Pose ouverte : pivot autour de la charnière (repère du mesh), ou levée verticale.
			engine::math::Mat4 open = engine::math::Mat4::Identity();
			if (e.mechanismLift)
				open = engine::math::Mat4::Translate(engine::math::Vec3{ 0.0f, e.mechanismTravel, 0.0f });
			else
			{
				const float a = e.mechanismTravel * 3.14159265f / 180.0f;
				engine::math::Mat4 rot = engine::math::Mat4::Identity();
				if (e.mechanismHingeAxis == 2)
				{
					// Rotation autour de Z (main droite, column-major : m[col * 4 + row]).
					const float c = std::cos(a), s = std::sin(a);
					rot.m[0] = c; rot.m[1] = s; rot.m[4] = -s; rot.m[5] = c;
				}
				else
					rot = engine::math::Mat4::RotateX(a);
				const engine::math::Vec3 h{ e.mechanismHinge[0], e.mechanismHinge[1], e.mechanismHinge[2] };
				open = engine::math::Mat4::Translate(h) * rot * engine::math::Mat4::Translate(engine::math::Vec3{ -h.x, -h.y, -h.z });
			}
			before = m_props.size();
			BuildPropFromMesh(e.mechanismMobileMesh, e.position.x, e.position.z, e.meshYawDeg, e.meshRotXDeg, e.meshScale, ii,
				/*solid*/ false, 0.0f, /*snapToGround*/ false, &open);
			if (m_props.size() > before)
			{
				openProp = static_cast<int>(m_props.size() - 1);
				m_props[static_cast<size_t>(openProp)].hidden = true;
			}
		}
		// Herse fermée : mur invisible en travers du passage (axe X local du mesh), rendu
		// franchissable quand le shard l'annonce ouverte. Étiquette = indice de l'interactible + 1.
		if (e.mechanismGateHalfWidthM > 0.0f && e.mechanismGateHeightM > 0.0f)
		{
			const float yaw = e.meshYawDeg * 3.14159265f / 180.0f;
			const float groundY = m_terrainCollider.GroundHeightAt(e.position.x, e.position.z);
			engine::gameplay::PropBox box;
			box.cx = e.position.x;
			box.cz = e.position.z;
			box.halfX = e.mechanismGateHalfWidthM;
			box.halfZ = 0.3f;
			// Mat4::RotateY envoie l'axe X local sur (cos, 0, -sin) et l'axe Z local sur (sin, 0, cos).
			box.axisX = engine::math::Vec3{ std::cos(yaw), 0.0f, -std::sin(yaw) };
			box.axisZ = engine::math::Vec3{ std::sin(yaw), 0.0f, std::cos(yaw) };
			box.loY = groundY - 1.0f;
			box.hiY = groundY + e.mechanismGateHeightM;
			box.wall = true;
			box.tag = static_cast<uint32_t>(index) + 1u;
			m_worldCollider.AddBox(box);
		}
		InteractableEntity& stored = m_interactables[index];
		stored.mechanismPropClosed = closedProp;
		stored.mechanismPropOpen = openProp;
		stored.mechanismOpen = false;
	}

	void Engine::SyncLootRolls()
	{
		if (!m_lootRollUi.IsInitialized())
			return;
		// Propositions : une carte par objet dans la fenêtre de tirage, qui s'ouvre d'elle-même.
		for (const engine::server::LootRollOfferMessage& offer : m_uiModelBinding.TakeLootRollOffers())
		{
			engine::network::LootRollNotificationPayload note{};
			note.rollId = offer.rollId;
			note.itemTemplateId = offer.itemId;
			note.itemName = offer.itemName;
			note.count = offer.quantity;
			note.durationSec = offer.durationSec;
			m_lootRollUi.OnRollNotification(note);
			if (!m_lootRollVisible)
			{
				m_lootRollVisible = true;
				m_lootRollAutoOpened = true;
			}
		}
		// Résultats : la carte disparaît, le bandeau de résultat s'affiche 5 s.
		for (const engine::server::LootRollResultMessage& result : m_uiModelBinding.TakeLootRollResults())
		{
			engine::network::LootRollResultNotificationPayload note{};
			note.rollId = result.rollId;
			note.winnerName = result.winnerName;
			note.winnerChoice = result.winnerChoice;
			note.winnerRoll = result.winnerDraw;
			note.itemTemplateId = result.itemId;
			note.itemName = result.itemName;
			note.count = result.quantity;
			m_lootRollUi.OnRollResultNotification(note);
		}
		m_lootRollUi.PruneExpired();
		// Plus aucun tirage : la fenêtre ouverte par un tirage se referme (celle que le
		// joueur a ouverte lui-même reste).
		if (m_lootRollAutoOpened && m_lootRollUi.GetState().pendingRolls.empty())
		{
			m_lootRollVisible = false;
			m_lootRollAutoOpened = false;
		}
		if (!m_lootRollVisible)
			m_lootRollAutoOpened = false;
	}

	void Engine::SyncMechanismVisuals(size_t firstIndex)
	{
		const engine::client::UIModel& model = m_uiModelBinding.GetModel();
		if (firstIndex == 0)
			m_mechanismRevisionApplied = model.mechanismRevision;
		for (size_t ii = firstIndex; ii < m_interactables.size(); ++ii)
		{
			InteractableEntity& e = m_interactables[ii];
			if (e.mechanismId.empty())
				continue;
			const bool open = model.mechanismOpen.find(e.mechanismId) != model.mechanismOpen.end();
			e.mechanismOpen = open;
			if (e.mechanismPropClosed >= 0 && static_cast<size_t>(e.mechanismPropClosed) < m_props.size())
				m_props[static_cast<size_t>(e.mechanismPropClosed)].hidden = open;
			if (e.mechanismPropOpen >= 0 && static_cast<size_t>(e.mechanismPropOpen) < m_props.size())
				m_props[static_cast<size_t>(e.mechanismPropOpen)].hidden = !open;
			if (e.mechanismGateHalfWidthM > 0.0f)
				(void)m_worldCollider.SetBoxesPassable(static_cast<uint32_t>(ii) + 1u, open);
		}
	}

	void Engine::TranslateStaticProps(float dx, float dz)
	{
		for (PropRenderable& prop : m_props)
		{
			// Translation pré-multipliée (matrice affine, column-major : colonne 3).
			prop.modelMatrix.m[12] += dx;
			prop.modelMatrix.m[14] += dz;
			prop.worldPos.x += dx;
			prop.worldPos.z += dz;
			prop.occluderCenter.x += dx;
			prop.occluderCenter.z += dz;
		}
		m_particles.Translate(dx, dz); // METEO.1
		// METEO.2 — l'abri affiché suit le décor ; un calcul en cours est repris à zéro.
		m_snowTracks.Translate(dx, dz);
		m_weatherShelter.Translate(dx, dz);
		m_weatherShelterX += dx;
		m_weatherShelterZ += dz;
		m_weatherShelterRow = -1;
		m_weatherShelterAgeS = 1.0e6f;
		// Cylindres et boîtes des props (le terrain du collisionneur suit le repère seul).
		m_worldCollider.Translate(dx, dz);
	}

	void Engine::RebuildCellWater()
	{
		if (!m_clientWaterScene)
			m_clientWaterScene = std::make_shared<engine::world::water::WaterScene>();
		engine::world::water::WaterScene& scene = *m_clientWaterScene;
		scene.lakes.clear();
		scene.rivers.clear();
		const double ox = m_renderFrame.OriginX();
		const double oz = m_renderFrame.OriginZ();
		auto toRender = [ox, oz](engine::math::Vec3 p) {
			p.x = static_cast<float>(static_cast<double>(p.x) - ox);
			p.z = static_cast<float>(static_cast<double>(p.z) - oz);
			return p;
		};
		bool haveSeaLevel = false;
		float seaLevelY = 0.0f;
		for (const auto& [id, global] : m_cellWaterGlobal)
		{
			(void)id;
			if (!haveSeaLevel)
				haveSeaLevel = cells::FindSeaLevel(global.lakes, seaLevelY);
			for (engine::world::water::LakeInstance lake : global.lakes)
			{
				for (engine::math::Vec3& v : lake.polygon)
					v = toRender(v);
				scene.lakes.push_back(std::move(lake));
			}
			for (engine::world::water::RiverInstance river : global.rivers)
			{
				for (engine::world::water::RiverNode& n : river.nodes)
					n.position = toRender(n.position);
				scene.rivers.push_back(std::move(river));
			}
		}

		// Lot D (bug 3) — mer de repli des cellules manquantes proches du joueur (non
		// générées : toutes maritimes ; ou en échec de chargement) : même nappe que la
		// mer d'une cellule générée, au niveau de la mer lu dans les water.bin. Carte
		// sans mer (Enfers : l'au-delà est un abîme) ou option coupée : rien.
		// Choix et limites : cf. src/client/world/cells/CellSeaFallback.h.
		m_cellWaterFallbackDirty = false;
		SelectCellFallbackSea(m_cellFallbackSeaCenter, m_cellFallbackSeaCells);
		const bool fallbackEnabled = haveSeaLevel && m_cfg.GetBool("world.cells.fallback_sea", true);
		size_t fallbackCount = 0;
		if (fallbackEnabled)
			for (const cells::CellCoord& cell : m_cellFallbackSeaCells)
			{
				scene.lakes.push_back(cells::MakeFallbackSeaLake(cell, seaLevelY, ox, oz));
				++fallbackCount;
			}
		if (fallbackCount > 0)
			LOG_DEBUG(Render, "[Cells] Mer de repli : {} cellule(s) manquante(s) autour de {} (niveau {:.1f} m)",
				fallbackCount, cells::LoreCellId(m_cellFallbackSeaCenter), seaLevelY);
		m_mistLakeFound = false; // contour de l'ancienne scène (METEO.3)
		m_mistLakeAmount = 0.0f;
		m_mistLakeTimer = 0.0f;
		// MET-01 : la scène a changé (repère de rendu, mer de repli) : boîtes de QueryWater refaites.
		m_terrainCollider.BindWater(m_clientWaterScene.get());
		m_waterClientSceneDirty = true;
		// EAU.6 — la grille de mer dépend de la scène et du repère de rendu.
		m_seaGridDirty = true;
	}

	void Engine::UpdateSeaGrid(const engine::math::Vec3& playerRenderPos)
	{
		if (!m_clientWaterScene)
			return;
		const engine::world::water::SeaGridSettings settings{};
		const float cx = engine::world::water::SnapToStep(playerRenderPos.x, settings.snapM);
		const float cz = engine::world::water::SnapToStep(playerRenderPos.z, settings.snapM);
		const bool moved = cx != m_seaGrid.centerX || cz != m_seaGrid.centerZ;
		// Bord échantillonné avant le chargement du sol : nouvel essai toutes les ~0,5 s.
		bool retry = false;
		if (!m_seaGridDirty && !moved && m_seaGrid.Valid() && m_seaGrid.unknownSamples > 0)
		{
			if (m_seaGridRetryFrames > 0)
				--m_seaGridRetryFrames;
			else
				retry = true;
		}
		if (!m_seaGridDirty && !moved && !retry)
			return;

		const bool hadGrid = m_seaGrid.Valid();
		const uint32_t previousUnknown = m_seaGrid.unknownSamples;
		const engine::world::cells::CellHeightFields* heights = m_cellHeights.get();
		const engine::world::water::SeaGroundSampler ground =
			[heights](float x, float z, bool& known) -> float {
				known = heights != nullptr && heights->IsLoadedAt(x, z);
				return known ? heights->HeightAt(x, z) : 0.0f;
			};
		engine::world::water::BuildSeaGrid(m_clientWaterScene->lakes, cx, cz, settings, ground, m_seaGrid);
		m_seaGridDirty = false;
		// La nage ne suit la houle que là où la mer est rendue en relief.
		m_terrainCollider.SetSeaWavesActive(m_seaGrid.Valid());
		m_seaGridRetryFrames = 30;
		// Nouvel essai qui n'a rien appris de plus sur le sol : rien à renvoyer.
		if (retry && m_seaGrid.unknownSamples == previousUnknown)
			return;
		// Ni mer avant ni mer après : le mesh d'eau n'a pas changé.
		if (!hadGrid && !m_seaGrid.Valid())
			return;
		m_waterClientSceneDirty = true;
	}

	bool Engine::IsCellMissingForSea(cells::CellCoord cell) const
	{
		if (!m_generatedCells.Contains(cell))
			return true;
		const uint32_t id = cells::CellZoneId(cell, m_activeCellMap);
		if (m_failedCells.count(id) == 0)
			return false;
		// Cellule en échec : sa propre mer (water.bin lu à part) suffit si elle existe.
		const auto it = m_cellWaterGlobal.find(id);
		if (it == m_cellWaterGlobal.end())
			return true;
		float ignored = 0.0f;
		return !cells::FindSeaLevel(it->second.lakes, ignored);
	}

	void Engine::SelectCellFallbackSea(cells::CellCoord center, std::vector<cells::CellCoord>& out) const
	{
		// Distance de vue : la plus grande entre le plan lointain et le terrain affiché.
		const double viewM = std::max(static_cast<double>(m_viewDistance.cameraFarM),
			static_cast<double>(m_cellTerrainDrawDistanceM));
		cells::SelectFallbackSeaCells(center, cells::FallbackSeaRadiusCells(viewM),
			[this](cells::CellCoord c) { return IsCellMissingForSea(c); }, out);
	}

	void Engine::MarkCellFailed(cells::CellCoord cell)
	{
		if (m_failedCells.insert(cells::CellZoneId(cell, m_activeCellMap)).second)
			m_cellWaterFallbackDirty = true;
	}

	bool Engine::RecordCellTerrains(VkCommandBuffer cmd, engine::render::Registry& reg, const engine::RenderState& rs)
	{
		bool first = true;
		for (CellRenderTile& tile : m_cellTiles)
		{
			if (!tile.terrain || !tile.terrain->IsValid())
				continue;
			// EAU.6 — sable sec / mouillé seulement dans une cellule qui a la mer.
			{
				float seaLevelY = 0.0f;
				const auto water = m_cellWaterGlobal.find(cells::CellZoneId(tile.cell, m_activeCellMap));
				const bool hasSea = water != m_cellWaterGlobal.end() && cells::FindSeaLevel(water->second.lakes, seaLevelY);
				tile.terrain->SetCoast(hasSea, seaLevelY, engine::world::water::kSeaRunUpM);
			}
			// Le premier terrain efface le GBuffer, les suivants dessinent par-dessus.
			tile.terrain->SetClearAttachments(first);
			tile.terrain->Record(
				m_vkDeviceContext.GetDevice(), cmd, reg,
				m_vkSwapchain.GetExtent(),
				m_fgGBufferAId, m_fgGBufferBId, m_fgGBufferCId,
				m_fgGBufferVelocityId, m_fgDepthId,
				rs.prevViewProjMatrix.m, rs.viewProjMatrix.m,
				rs.camera.position, rs.frustum);
			first = false;
		}
		return !first;
	}

	bool Engine::HasCellTerrainToDraw() const
	{
		return std::any_of(m_cellTiles.begin(), m_cellTiles.end(),
			[](const CellRenderTile& t) { return t.terrain && t.terrain->IsValid(); });
	}

	void Engine::UpdateLandShare(double dtS)
	{
		// Mesure deux fois par seconde (72 sondes de hauteur), lissée sur ≈ 2 s.
		m_landShareTimerS -= dtS;
		if (m_landShareTimerS <= 0.0)
		{
			m_landShareTimerS = 0.5;
			m_landShareTarget = 0.0f;
			float seaLevelY = 0.0f;
			if (m_cellWorld && !IsLunarMapActive() && m_clientWaterScene
				&& cells::FindSeaLevel(m_clientWaterScene->lakes, seaLevelY))
			{
				const engine::math::Vec3 p = m_characterController.GetPosition();
				const float reach = std::clamp(m_cellTerrainDrawDistanceM > 0.0f ? m_cellTerrainDrawDistanceM : 900.0f, 300.0f, 2500.0f);
				m_landShareTarget = engine::render::LandShareAroundCamera(
					[this](float x, float z) { return m_terrainCollider.GroundHeightAt(x, z); },
					p.x, p.z, seaLevelY, reach);
			}
		}
		m_landShare += (m_landShareTarget - m_landShare) * (1.0f - std::exp(-static_cast<float>(dtS) / 2.0f));
	}

	float Engine::SampleGroundHeight(float x, float z) const
	{
		if (m_cellWorld)
			return m_terrainCollider.GroundHeightAt(x, z);
		return m_terrain.SampleHeightAtWorldXZ(x, z);
	}

	void Engine::ShutdownCellWorld()
	{
		if (!m_cellWorld)
			return;
		// Thread de travail arrêté d'abord (aucun résultat ne doit arriver après).
		m_cellLoader.Stop();
		m_cellReady.clear();
		VkDevice device = m_vkDeviceContext.IsValid() ? m_vkDeviceContext.GetDevice() : VK_NULL_HANDLE;
		for (CellRenderTile& tile : m_cellTiles)
			if (tile.terrain && device != VK_NULL_HANDLE)
				tile.terrain->Destroy(device);
		m_cellTiles.clear();
		DestroyRetiredCellTiles(true);
		m_cellCollider.SetCells({});
	}

	void Engine::InvalidateCellTerrainFramebuffers()
	{
		if (!m_vkDeviceContext.IsValid())
			return;
		for (CellRenderTile& tile : m_cellTiles)
			if (tile.terrain && tile.terrain->IsValid())
				tile.terrain->InvalidateFramebufferCache(m_vkDeviceContext.GetDevice());
		for (RetiredCellTile& r : m_retiredCellTiles)
			if (r.tile.terrain && r.tile.terrain->IsValid())
				r.tile.terrain->InvalidateFramebufferCache(m_vkDeviceContext.GetDevice());
	}

	void Engine::AppendInteractables(const engine::core::Config& cfg, double originX, double originZ)
	{
		const int icount = static_cast<int>(cfg.GetInt("world.interactables.count", 0));
		for (int ii = 0; ii < icount; ++ii)
		{
			const std::string base = "world.interactables." + std::to_string(ii) + ".";
			InteractableEntity e;
			e.position = engine::math::Vec3{
				static_cast<float>(cfg.GetDouble(base + "x", 0.0) - originX), 0.0f,
				static_cast<float>(cfg.GetDouble(base + "z", 0.0) - originZ) };
			e.radius = static_cast<float>(cfg.GetDouble(base + "radius", 2.5));
			e.isNpc = cfg.GetBool(base + "npc", false);
			e.label = cfg.GetString(base + "label", "?");
			e.message = cfg.GetString(base + "message", "");
			e.meshPath = cfg.GetString(base + "mesh", "");
			e.meshScale = static_cast<float>(cfg.GetDouble(base + "scale", 1.0));
			e.meshYawDeg = static_cast<float>(cfg.GetDouble(base + "yaw_deg", 0.0));
			e.meshRotXDeg = static_cast<float>(cfg.GetDouble(base + "rot_x_deg", 0.0));
			const int dcount = static_cast<int>(cfg.GetInt(base + "dialogue.count", 0));
			for (int dj = 0; dj < dcount; ++dj)
				e.dialogue.push_back(cfg.GetString(base + "dialogue." + std::to_string(dj), ""));
			// Cellule de dialogue PNJ : sous-titre (role) + arbre moderne
			// (fallback legacy depuis e.dialogue si pas de dialogue_tree).
			e.role = cfg.GetString(base + "role", "");
			e.dialogueTree = engine::client::LoadDialogueTree(cfg, base, e.dialogue);
			// SP2 — id réseau du PNJ (ex. "npc:elder_marn"), utilisé pour envoyer un
			// Talk à l'ouverture du dialogue (\see OpenDialogue) puis comme cible
			// des QuestAccept/TurnInRequest. Vide = pas de PNJ quête (aucun Talk envoyé).
			e.npcTargetId = cfg.GetString(base + "npc_target_id", "");
			// Boîte à outils — siège : direction regardée une fois assis, décalage vertical.
			e.isSeat = cfg.GetBool(base + "seat", false);
			e.seatDirX = static_cast<float>(cfg.GetDouble(base + "seat_dir_x", 0.0));
			e.seatDirZ = static_cast<float>(cfg.GetDouble(base + "seat_dir_z", 1.0));
			e.seatYOffset = static_cast<float>(cfg.GetDouble(base + "seat_y_offset", 0.0));
			e.seatHeight = static_cast<float>(cfg.GetDouble(base + "seat_height", 0.0)); // FIX.22
			e.groundOffset = static_cast<float>(cfg.GetDouble(base + "ground_offset", 0.0)); // 18/12/2026
			e.seatLie = cfg.GetString(base + "seat_pose", "") == "lie"; // lit : le joueur s'allonge
			// Lot 3 (08/12/2026) — objet de quête (indice, cage…).
			e.questObjectId = cfg.GetString(base + "quest_object", "");
			// Boîte à outils (07/12/2026) — objet à deux états (levier, herse, trappe, coffre).
			e.mechanismId = cfg.GetString(base + "mechanism", "");
			if (!e.mechanismId.empty())
			{
				e.mechanismUsable = cfg.GetBool(base + "mechanism_usable", false);
				e.mechanismMobileMesh = cfg.GetString(base + "mobile_mesh", "");
				e.mechanismLift = cfg.GetString(base + "motion", "rotate") == "lift";
				e.mechanismHinge[0] = static_cast<float>(cfg.GetDouble(base + "hinge_x", 0.0));
				e.mechanismHinge[1] = static_cast<float>(cfg.GetDouble(base + "hinge_y", 0.0));
				e.mechanismHinge[2] = static_cast<float>(cfg.GetDouble(base + "hinge_z", 0.0));
				e.mechanismHingeAxis = cfg.GetString(base + "hinge_axis", "x") == "z" ? 2 : 0;
				e.mechanismTravel = static_cast<float>(cfg.GetDouble(base + "travel", 0.0));
				e.mechanismBaseSolid = cfg.GetBool(base + "solid", true);
				e.mechanismGateHalfWidthM = static_cast<float>(cfg.GetDouble(base + "gate_half_width", 0.0));
				e.mechanismGateHeightM = static_cast<float>(cfg.GetDouble(base + "gate_height", 0.0));
			}
			m_interactables.push_back(e);
		}
	}
}
