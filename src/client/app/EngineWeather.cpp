// METEO.1 (31/12/2026) — météo, particules de combat et sonde des salles closes, côté moteur.
//
// Le shard annonce le temps (WeatherUpdate) ; ce fichier le transmet à WeatherSystem (fondus),
// tient la carte des abris autour de la caméra, cumule la chute et le vent, et prépare à chaque
// image ce que dessine WeatherFxPass. Doc : docs/meteo/METEO.1_meteo_du_monde.md.

#include "src/client/app/Engine.h"

#include "src/client/render/ClothWind.h"
#include "src/client/render/CombatFxRules.h"
#include "src/client/render/InteriorProbe.h"
#include "src/client/render/clouds/WeatherKindMap.h"
#include "src/shared/core/Log.h"
#include "src/shared/world/WorldCells.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>

namespace engine
{
	namespace
	{
		/// Vitesses de chute moyennes (m/s) : mêmes valeurs que weather_fx.vert (motion).
		constexpr float kRainFallMps = 9.5f;
		constexpr float kSnowFallMps = 1.15f;
		constexpr float kSandFallMps = 0.25f;
		/// Décalage du vent replié sans saut visible : multiple commun des boîtes du shader
		/// (22 et 56 m) après leurs facteurs 0,75, 0,8 et 1.
		constexpr float kWindWrapM = 24640.0f;
		/// Chute et horloge repliées : un saut d'une image, au plus toutes les 35 min de pluie.
		constexpr float kFallWrapM = 20000.0f;
		/// Assombrissement de zone à partir duquel une salle est close (même seuil que
		/// lighting.frag : Oracle, Échos ; pas le gouffre ni les sous-bois).
		constexpr float kClosedRoomDarkness = 0.88f;
	}

	void Engine::ApplyServerWeather(const engine::server::WeatherUpdateMessage& message)
	{
		m_serverWeather = message;
		m_hasServerWeather = true;
		// Lune : aucun temps (le shard l'annonce déjà clair ; garde pour un shard plus ancien).
		const bool none = IsLunarMapActive();
		engine::render::WeatherState state = none ? engine::render::WeatherState::Clear
			: engine::render::MapServerKindToWeatherState(message.kind);
		// Il ne pleut ni ne neige jamais sur le désert, même quand la région est sous l'averse.
		if (m_weatherInDesert)
			state = engine::render::DryWeatherState(state);
		m_weatherSystem.SetSnowLine(static_cast<float>(message.snowLineM));
		m_weatherSystem.SetWind(none ? 0.0f : static_cast<float>(message.windSpeedMps),
			static_cast<float>(message.windYaw256) / 256.0f * 6.28318530718f, message.immediate);
		m_weatherSystem.SetWeather(state, static_cast<float>(message.intensityPct) / 100.0f, message.immediate);
	}

	void Engine::ReapplyServerWeather()
	{
		if (!m_hasServerWeather)
			return;
		engine::server::WeatherUpdateMessage message = m_serverWeather;
		message.immediate = true;
		ApplyServerWeather(message);
	}

	void Engine::UpdateWeatherDesert(float dt)
	{
		m_weatherDesertTimer -= dt;
		if (m_weatherDesertTimer > 0.0f)
			return;
		m_weatherDesertTimer = 0.5f;
		namespace cells = engine::world::cells;
		const engine::math::Vec3 pos = m_characterController.GetPosition();
		const double gx = m_renderFrame.ToGlobalX(pos.x);
		const double gz = m_renderFrame.ToGlobalZ(pos.z);
		// Téléportation, entrée en jeu : pas de fondu, sinon il pleuvrait 30 s sur le sable.
		if (std::hypot(gx - m_weatherDesertX, gz - m_weatherDesertZ) > 150.0)
			m_weatherDesertJump = true;
		m_weatherDesertX = gx;
		m_weatherDesertZ = gz;
		bool desert = false;
		if (m_cellWorld && m_activeCellMap == cells::CellMap::Royaumes)
		{
			const cells::CellCoord cell = cells::CellFromPosition(gx, gz);
			const cells::CellPoint mn = cells::CellMinCorner(cell);
			char code = '\0';
			for (const CellRenderTile& tile : m_cellTiles)
				if (tile.cell.n == cell.n && tile.cell.e == cell.e)
				{
					code = engine::audio::BiomeAt(tile.biomeGrid, tile.biomeGridSize, gx, gz, mn.x, mn.z, cells::kCellSizeMeters);
					break;
				}
			if (code == '\0')
				return; // cellule pas encore chargée : on garde l'état, et le saut en attente
			desert = engine::audio::BiomeFamilyOf(code) == engine::audio::BiomeFamily::Desert;
		}
		const bool immediate = m_weatherDesertJump;
		m_weatherDesertJump = false;
		if (desert == m_weatherInDesert)
			return;
		m_weatherInDesert = desert;
		if (!m_hasServerWeather)
			return;
		engine::server::WeatherUpdateMessage message = m_serverWeather;
		message.immediate = immediate;
		ApplyServerWeather(message);
	}

	float Engine::CurrentRainAmount() const
	{
		return m_weatherSystem.RainAmount(m_characterController.GetPosition().y);
	}

	float Engine::CurrentWetness() const
	{
		// Pas de flaques là où il neige.
		return m_weatherSystem.Wetness() * (1.0f - m_weatherSystem.SnowShare(m_characterController.GetPosition().y));
	}

	void Engine::RefreshWeatherShelter(const engine::math::Vec3& eye)
	{
		// Les gouttes s'arrêtent au sol, ou à la surface d'un lac, d'une rivière ou de la mer. L'eau
		// est cherchée une fois par carré de 4 m (elle est plane) ; sur la rive, le sol plus haut
		// que l'eau l'emporte. Sonde très basse : la surface est rendue quel que soit le fond.
		static constexpr float kWaterStepM = 4.0f;
		static constexpr float kNoWaterY = -1.0e6f;
		static thread_local std::unordered_map<uint64_t, float> waterY;
		waterY.clear();
		m_weatherShelter.Reset(eye.x, eye.z, [this](float x, float z) {
			const int32_t i = static_cast<int32_t>(std::floor(x / kWaterStepM));
			const int32_t j = static_cast<int32_t>(std::floor(z / kWaterStepM));
			const uint64_t key = (static_cast<uint64_t>(static_cast<uint32_t>(i)) << 32) | static_cast<uint32_t>(j);
			const auto [it, added] = waterY.try_emplace(key, kNoWaterY);
			if (added)
			{
				engine::gameplay::IWorldCollider::WaterQuery q;
				const engine::math::Vec3 probe{ (static_cast<float>(i) + 0.5f) * kWaterStepM, -1.0e5f, (static_cast<float>(j) + 0.5f) * kWaterStepM };
				if (m_terrainCollider.QueryWater(probe, q))
					it->second = q.surfaceY;
			}
			const float ground = SampleGroundHeight(x, z);
			return std::isfinite(ground) ? std::max(ground, it->second) : ground;
		});
		// Pièces couvrantes du décor (toits, tentes, auvents, étages) proches de la caméra.
		constexpr float kReachM = 0.5f * engine::render::WeatherShelter::kSize * engine::render::WeatherShelter::kCellM + 12.0f;
		static thread_local std::vector<ScatterLayer> layers;
		layers.clear();
		GatherScatterLayers(layers);
		const std::vector<std::string>& paths = m_scatterField.MeshPaths();
		// Un mesh ne change pas de nature : réponse gardée par identifiant.
		if (m_weatherCoverMesh.size() < paths.size())
		{
			const size_t first = m_weatherCoverMesh.size();
			m_weatherCoverMesh.resize(paths.size());
			for (size_t i = first; i < paths.size(); ++i)
				m_weatherCoverMesh[i] = engine::render::WeatherShelter::IsCoverMesh(paths[i]) ? 1u : 0u;
		}
		static thread_local std::vector<uint32_t> nearItems;
		for (const ScatterLayer& layer : layers)
		{
			if (layer.field == nullptr || layer.farProxy)
				continue;
			const engine::math::Vec3 local{ eye.x - layer.offsetX, eye.y, eye.z - layer.offsetZ };
			nearItems.clear();
			layer.field->GatherNearXZ(local.x, local.z, kReachM, nearItems);
			for (const uint32_t index : nearItems)
			{
				const engine::world::scatter::ScatterItem& item = layer.field->Item(index);
				if (item.meshId >= m_scatterMeshes.size() || item.meshId >= m_weatherCoverMesh.size()
					|| m_weatherCoverMesh[item.meshId] == 0u || !m_scatterMeshes[item.meshId].valid)
					continue;
				engine::math::Mat4 model = item.model;
				model.m[12] += layer.offsetX;
				model.m[14] += layer.offsetZ;
				m_weatherShelter.AddCover(model, m_scatterMeshes[item.meshId].localMin, m_scatterMeshes[item.meshId].localMax);
			}
		}
		// Salles creusées dans le rocher (Oracle, Échos) : closes jusqu'à la voûte.
		for (const AmbianceZone& az : m_ambianceZones)
			if (az.darkness >= kClosedRoomDarkness)
				m_weatherShelter.AddRoom(az.x, az.z, az.radiusM, az.topY);
	}

	void Engine::UpdateWeather(float dt, const engine::render::Camera& camera, bool inGame)
	{
		const engine::client::UIModel& model = m_uiModelBinding.GetModel();
		if (model.weatherRevision != m_weatherRevisionApplied)
		{
			m_weatherRevisionApplied = model.weatherRevision;
			ApplyServerWeather(model.weather);
		}
		if (inGame)
			UpdateWeatherDesert(dt);
		m_weatherSystem.Tick(dt);
		m_particles.Tick(dt);

		// Chute et vent cumulés : la position de chaque goutte en dépend (weather_fx.vert).
		m_weatherFall[0] = std::fmod(m_weatherFall[0] + kRainFallMps * dt, kFallWrapM);
		m_weatherFall[1] = std::fmod(m_weatherFall[1] + kSnowFallMps * dt, kFallWrapM);
		m_weatherFall[2] = std::fmod(m_weatherFall[2] + kSandFallMps * dt, kFallWrapM);
		m_weatherFall[3] = std::fmod(m_weatherFall[3] + dt, 3600.0f);
		const float wind = m_weatherSystem.WindSpeed();
		m_weatherWindOffset[0] = std::fmod(m_weatherWindOffset[0] + wind * m_weatherSystem.WindDirX() * dt, kWindWrapM);
		m_weatherWindOffset[1] = std::fmod(m_weatherWindOffset[1] + wind * m_weatherSystem.WindDirZ() * dt, kWindWrapM);
		m_weatherDt = dt;

		// Horloge des étoffes et des feuillages : avance plus vite par vent fort.
		const float base = static_cast<float>(m_cfg.GetDouble("render.wind.cloth_strength", 1.0));
		m_windStrength = engine::render::ClothWindStrengthForSpeed(base, wind);
		m_windClock += dt * engine::render::ClothWindClockRate(m_windStrength);
		if (m_windClock > 36000.0f)
			m_windClock -= 36000.0f;

		// Abri : recalculé quand la caméra a bougé de 4 m, ou toutes les 2 s (décor qui se charge).
		m_weatherShelterAgeS += dt;
		const float moved = std::hypot(camera.position.x - m_weatherShelterX, camera.position.z - m_weatherShelterZ);
		const bool falling = m_weatherSystem.RainAmount(camera.position.y) + m_weatherSystem.SnowAmount(camera.position.y)
			+ m_weatherSystem.SandAmount() > 0.001f;
		if (inGame && falling && (moved > 4.0f || m_weatherShelterAgeS > 2.0f))
		{
			RefreshWeatherShelter(camera.position);
			m_weatherShelterX = camera.position.x;
			m_weatherShelterZ = camera.position.z;
			m_weatherShelterAgeS = 0.0f;
		}
		const engine::math::Vec3 player = m_characterController.GetPosition();
		const bool sheltered = falling && m_weatherShelter.IsSheltered(player.x, player.y + 0.8f, player.z);
		m_weatherShelteredAmount += ((sheltered ? 1.0f : 0.0f) - m_weatherShelteredAmount) * (1.0f - std::exp(-dt / 0.6f));

		// Tonnerre : suit son éclair de 1 à 5 s.
		if (m_weatherSystem.ConsumeThunder() && inGame && m_audioEngine.IsDeviceReady())
			m_audioEngine.Play2D("amb_thunder");
	}

	void Engine::FillWeatherFx(RenderState& out, bool inGame)
	{
		WeatherFxFrame& fx = out.weatherFx;
		const engine::render::Camera& cam = out.camera;
		std::memcpy(fx.ubo.viewProj, out.viewProjMatrix.m, sizeof(fx.ubo.viewProj));
		std::memcpy(fx.ubo.prevViewProj, out.prevViewProjMatrix.m, sizeof(fx.ubo.prevViewProj));
		fx.ubo.cameraPos[0] = cam.position.x;
		fx.ubo.cameraPos[1] = cam.position.y;
		fx.ubo.cameraPos[2] = cam.position.z;
		fx.ubo.cameraPos[3] = std::clamp(m_weatherDt, 0.0f, 0.1f);
		// Axes de la caméra dans le monde : lignes de la matrice de vue (column-major).
		const float* v = out.viewMatrix.m;
		fx.ubo.cameraRight[0] = v[0]; fx.ubo.cameraRight[1] = v[4]; fx.ubo.cameraRight[2] = v[8];
		fx.ubo.cameraUp[0] = v[1]; fx.ubo.cameraUp[1] = v[5]; fx.ubo.cameraUp[2] = v[9];
		const float wind = m_weatherSystem.WindSpeed();
		fx.ubo.wind[0] = m_weatherWindOffset[0];
		fx.ubo.wind[1] = wind * m_weatherSystem.WindDirX();
		fx.ubo.wind[2] = m_weatherWindOffset[1];
		fx.ubo.wind[3] = wind * m_weatherSystem.WindDirZ();
		std::memcpy(fx.ubo.fall, m_weatherFall, sizeof(fx.ubo.fall));

		// Lumière reçue par une goutte : horizon et un peu de soleil ou de lune, assombris par la
		// couverture nuageuse, jamais tout à fait noirs la nuit ; éclair en plus.
		const engine::render::DayNightCycle::State& dn = m_dayNight.GetState();
		const float flash = m_weatherSystem.LightningFlash();
		const float overcast = 1.0f - 0.45f * std::max(m_weatherSystem.StormAmount(), 0.5f * m_weatherSystem.RainAmount(cam.position.y));
		for (int i = 0; i < 3; ++i)
			fx.ubo.light[i] = std::max((0.60f * dn.skyHorizon[i] + 0.10f * dn.lightColor[i]) * overcast, 0.012f) + 0.8f * flash;
		// Angle d'un pixel (rad) : hauteur du champ divisée par la hauteur de l'écran.
		const float projY = std::fabs(out.projMatrix.m[5]);
		const float height = static_cast<float>(std::max(1u, m_vkSwapchain.GetExtent().height));
		fx.ubo.light[3] = projY > 1e-4f ? 2.0f / (projY * height) : 0.001f;

		const float share = inGame && m_cfg.GetBool("render.weather.enabled", true) ? 1.0f : 0.0f;
		fx.ubo.amounts[0] = share * m_weatherSystem.RainAmount(cam.position.y);
		fx.ubo.amounts[1] = share * m_weatherSystem.SnowAmount(cam.position.y);
		fx.ubo.amounts[2] = share * m_weatherSystem.SandAmount();
		fx.ubo.amounts[3] = fx.ubo.amounts[0];
		if (fx.ubo.amounts[0] + fx.ubo.amounts[1] + fx.ubo.amounts[2] > 0.0f)
			fx.shelter = m_weatherShelter;
		if (inGame)
			m_particles.Build(cam.position, fx.particles);
		else
			fx.particles.clear();

		FillInteriorProbe(out);
	}

	void Engine::FillInteriorProbe(RenderState& out)
	{
		// Salle close la plus proche : sonde en son centre, à hauteur d'homme, à partir des lumières
		// de la salle. Lissée (≈ 0,5 s) : les flammes vacillent sans faire palpiter les murs.
		const bool closed = out.ambianceZone[3] >= kClosedRoomDarkness;
		engine::render::InteriorProbe target{};
		if (closed)
		{
			const float cx = out.ambianceZone[0], cz = out.ambianceZone[1], radius = out.ambianceZone[2];
			static thread_local std::vector<engine::render::InteriorProbeLight> lights;
			lights.clear();
			for (const engine::render::ActivePointLight& l : m_dynamicLights.GetActiveLights())
			{
				if (std::hypot(l.position[0] - cx, l.position[2] - cz) > radius
					|| l.position[1] < out.ambianceZoneY[0] - 4.0f || l.position[1] > out.ambianceZoneY[1] + 4.0f)
					continue;
				lights.push_back({ { l.position[0], l.position[1], l.position[2] }, { l.color[0], l.color[1], l.color[2] }, l.intensity });
			}
			target = engine::render::ComputeInteriorProbe(lights.data(), lights.size(), cx, out.ambianceZoneY[0] + 1.7f, cz, radius);
		}
		else
			target = engine::render::ComputeInteriorProbe(nullptr, 0, 0.0f, 0.0f, 0.0f, 1.0f);
		const float k = m_interiorProbeValid && closed ? 1.0f - std::exp(-m_weatherDt / 0.5f) : 1.0f;
		for (int a = 0; a < 6; ++a)
			for (int c = 0; c < 4; ++c)
				m_interiorProbe.axis[a][c] += (target.axis[a][c] - m_interiorProbe.axis[a][c]) * k;
		m_interiorProbeValid = closed;
		out.interiorProbe = m_interiorProbe;
	}

	void Engine::RecordWeatherFx(VkCommandBuffer cmd, engine::render::Registry& reg, const RenderState& rs, uint32_t frameIdx)
	{
		if (!m_weatherFxPass.IsValid())
			return;
		// Densité : préréglage graphique et réglage du joueur.
		const float density = std::clamp(static_cast<float>(m_cfg.GetDouble("render.weather.density", 1.0)), 0.0f, 2.0f)
			* std::clamp(m_viewDistance.scatterScale, 0.35f, 1.0f);
		engine::render::WeatherFxCounts counts;
		for (uint32_t* n : { &counts.rain, &counts.snow, &counts.sand, &counts.splash })
			*n = static_cast<uint32_t>(static_cast<float>(*n) * density);
		m_weatherFxPass.Record(m_vkDeviceContext.GetDevice(), cmd, reg, m_vkSwapchain.GetExtent(),
			m_fgDepthId, m_fgSceneColorHDRPostWaterId, m_fgFxVelocityId,
			rs.weatherFx.ubo, counts, rs.weatherFx.shelter, rs.weatherFx.particles, frameIdx);
	}

	void Engine::SpawnCombatFx(std::string_view soundId, const engine::math::Vec3& position)
	{
		const std::string_view fx = engine::render::CombatFxForCue(soundId);
		if (!fx.empty() && m_cfg.GetBool("render.combat_particles", true))
			(void)m_particles.Spawn(fx, position);
	}

	engine::render::AerialFogRange Engine::ApplyWeatherToFog(engine::render::AerialFogRange range) const
	{
		if (!(range.endM > range.startM))
			return range;
		// Portée de vue visée par chaque temps (m) à pleine intensité, puis la plus courte des trois.
		const float y = m_characterController.GetPosition().y;
		const auto toward = [](float from, float to, float k) { return from > to ? from + (to - from) * std::clamp(k, 0.0f, 1.0f) : from; };
		const float fog = m_weatherSystem.FogAmount();
		const float sand = m_weatherSystem.SandAmount();
		const float snow = m_weatherSystem.SnowAmount(y);
		const float rain = m_weatherSystem.RainAmount(y);
		float end = toward(range.endM, 90.0f, fog);
		end = std::min(end, toward(range.endM, 70.0f, sand));
		end = std::min(end, toward(range.endM, 160.0f, snow));
		end = std::min(end, toward(range.endM, 320.0f, rain));
		// Dans une salle close, l'air reste clair.
		end += (range.endM - end) * std::clamp(m_ambianceDarkness, 0.0f, 1.0f);
		const float ratio = end / range.endM;
		range.startM *= ratio * ratio;
		range.endM = end;
		// Le bas du ciel et l'eau rejoignent la brume, sinon l'horizon ressort net derrière elle.
		range.highHaze = std::max(range.highHaze, 0.95f * std::clamp(1.0f - ratio, 0.0f, 1.0f));
		return range;
	}
}
