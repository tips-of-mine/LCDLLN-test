// METEO.1 (31/12/2026) — météo, particules de combat et sonde des salles closes, côté moteur.
//
// Le shard annonce le temps (WeatherUpdate) ; ce fichier le transmet à WeatherSystem (fondus),
// tient la carte des abris autour de la caméra, cumule la chute et le vent, et prépare à chaque
// image ce que dessine WeatherFxPass. Doc : docs/meteo/METEO.1_meteo_du_monde.md.
// METEO.2 (01/01/2027) — neige au sol, flaques, empreintes, respiration, ciel couvert.

#include "src/client/app/Engine.h"

#include "src/client/render/ClothWind.h"
#include "src/client/render/CombatFxRules.h"
#include "src/client/render/InteriorProbe.h"
#include "src/client/render/clouds/WeatherKindMap.h"
#include "src/shared/core/Log.h"
#include "src/shared/world/WorldCells.h"

#include <algorithm>
#include <chrono>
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
			const char code = BiomeCodeAtGlobal(gx, gz);
			if (code == '\0')
				return; // cellule pas encore chargée : on garde l'état, et le saut en attente
			desert = engine::audio::BiomeFamilyOf(code) == engine::audio::BiomeFamily::Desert;
		}
		const bool immediate = m_weatherDesertJump;
		m_weatherDesertJump = false;
		if (desert == m_weatherInDesert)
			return;
		m_weatherInDesert = desert;
		m_weatherSystem.SetMeltRate(desert ? 6.0f : 1.0f); // la neige ne tient pas sur le sable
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
		// Sol mouillé sous la limite de neige : lighting.frag y retire, pixel par pixel, la part de
		// neige due à l'altitude. SnowShare très bas = part du seul temps « neige ».
		return m_weatherSystem.Wetness() * (1.0f - m_weatherSystem.SnowShare(-1.0e6f));
	}

	float Engine::CurrentSnowCover() const
	{
		return m_weatherSystem.SnowCoverAt(m_characterController.GetPosition().y);
	}

	float Engine::WeatherSurfaceHeight(float x, float z)
	{
		// Les gouttes s'arrêtent au sol, ou à la surface d'un lac, d'une rivière ou de la mer. L'eau
		// est cherchée une fois par carré de 4 m (elle est plane) ; sur la rive, le sol plus haut
		// que l'eau l'emporte. Sonde très basse : la surface est rendue quel que soit le fond.
		constexpr float kWaterStepM = 4.0f;
		constexpr float kNoWaterY = -1.0e6f;
		const int32_t i = static_cast<int32_t>(std::floor(x / kWaterStepM));
		const int32_t j = static_cast<int32_t>(std::floor(z / kWaterStepM));
		const uint64_t key = (static_cast<uint64_t>(static_cast<uint32_t>(i)) << 32) | static_cast<uint32_t>(j);
		const auto [it, added] = m_weatherWaterY.try_emplace(key, kNoWaterY);
		if (added)
		{
			engine::gameplay::IWorldCollider::WaterQuery q;
			const engine::math::Vec3 probe{ (static_cast<float>(i) + 0.5f) * kWaterStepM, -1.0e5f, (static_cast<float>(j) + 0.5f) * kWaterStepM };
			if (m_terrainCollider.QueryWater(probe, q))
				it->second = q.surfaceY;
		}
		const float ground = SampleGroundHeight(x, z);
		return std::isfinite(ground) ? std::max(ground, it->second) : ground;
	}

	void Engine::AddWeatherCovers(const ScatterLayer& layer)
	{
		// Pièces couvrantes du décor (toits, tentes, auvents, étages) proches de la caméra.
		constexpr float kReachM = 0.5f * engine::render::WeatherShelter::kSize * engine::render::WeatherShelter::kCellM + 12.0f;
		if (layer.field == nullptr || layer.farProxy)
			return;
		static thread_local std::vector<uint32_t> nearItems;
		nearItems.clear();
		layer.field->GatherNearXZ(m_weatherShelterNextX - layer.offsetX, m_weatherShelterNextZ - layer.offsetZ, kReachM, nearItems);
		for (const uint32_t index : nearItems)
		{
			const engine::world::scatter::ScatterItem& item = layer.field->Item(index);
			if (item.meshId >= m_scatterMeshes.size() || item.meshId >= m_weatherCoverMesh.size()
				|| m_weatherCoverMesh[item.meshId] == 0u || !m_scatterMeshes[item.meshId].valid)
				continue;
			engine::math::Mat4 model = item.model;
			model.m[12] += layer.offsetX;
			model.m[14] += layer.offsetZ;
			m_weatherShelterNext.AddCover(model, m_scatterMeshes[item.meshId].localMin, m_scatterMeshes[item.meshId].localMax);
		}
	}

	void Engine::UpdateWeatherShelter(float dt, const engine::math::Vec3& eye, bool needed)
	{
		// METEO.2 (retour du 01/01/2027, saccades toutes les 1 à 4 s sous la pluie) : le calcul
		// complet (4 096 hauteurs de sol, eau, toits) se faisait en une seule image, toutes les 2 s
		// ou tous les 4 m. Il avance maintenant d'un petit morceau par image.
		constexpr float kShelterBudgetMs = 0.4f;
		m_weatherShelterAgeS += dt;
		if (!needed)
		{
			m_weatherShelterRow = -1;
			return;
		}
		if (m_weatherShelterRow < 0)
		{
			const float moved = std::hypot(eye.x - m_weatherShelterX, eye.z - m_weatherShelterZ);
			if (moved <= 4.0f && m_weatherShelterAgeS <= 2.0f)
				return;
			m_weatherShelterNext.Begin(eye.x, eye.z);
			m_weatherShelterNextX = eye.x;
			m_weatherShelterNextZ = eye.z;
			m_weatherShelterRow = 0;
			m_weatherShelterLayer = 0;
			m_weatherWaterY.clear();
		}
		using Clock = std::chrono::steady_clock;
		const Clock::time_point start = Clock::now();
		const auto spent = [&start] { return std::chrono::duration<float, std::milli>(Clock::now() - start).count() > kShelterBudgetMs; };
		const auto ground = [this](float x, float z) { return WeatherSurfaceHeight(x, z); };
		while (m_weatherShelterRow < engine::render::WeatherShelter::kSize)
		{
			m_weatherShelterRow = m_weatherShelterNext.FillRows(m_weatherShelterRow, 1, ground);
			if (spent())
				return;
		}
		// Un mesh ne change pas de nature : réponse gardée par identifiant.
		const std::vector<std::string>& paths = m_scatterField.MeshPaths();
		for (size_t i = m_weatherCoverMesh.size(); i < paths.size(); ++i)
			m_weatherCoverMesh.push_back(engine::render::WeatherShelter::IsCoverMesh(paths[i]) ? 1u : 0u);
		// Liste relue à chaque image : une cellule peut se charger ou partir pendant le calcul (un
		// champ manqué l'est jusqu'au calcul suivant, 2 s au plus).
		static thread_local std::vector<ScatterLayer> layers;
		layers.clear();
		GatherScatterLayers(layers);
		while (m_weatherShelterLayer < layers.size())
		{
			AddWeatherCovers(layers[m_weatherShelterLayer++]);
			if (spent())
				return;
		}
		// Salles creusées dans le rocher (Oracle, Échos) : closes jusqu'à la voûte.
		for (const AmbianceZone& az : m_ambianceZones)
			if (az.darkness >= kClosedRoomDarkness)
				m_weatherShelterNext.AddRoom(az.x, az.z, az.radiusM, az.topY);
		m_weatherShelter = m_weatherShelterNext;
		m_weatherShelterX = m_weatherShelterNextX;
		m_weatherShelterZ = m_weatherShelterNextZ;
		m_weatherShelterAgeS = 0.0f;
		m_weatherShelterRow = -1;
	}

	void Engine::BreatheAndWalk(uint64_t walkerId, const engine::math::Vec3& feet, float yaw, float heightM, float mouthForwardM,
		bool walks, float strideM, float footLengthM, float dt)
	{
		if (walks)
			m_snowTracks.Walk(walkerId, feet.x, feet.y, feet.z, m_weatherSystem.SnowCoverAt(feet.y) > 0.15f, strideM, footLengthM);
		if (m_weatherSystem.SnowAmount(feet.y) <= 0.05f)
			return;
		// Une expiration toutes les 2,8 à 3,8 s, décalée d'un personnage à l'autre.
		const float phase = static_cast<float>(((walkerId * 2654435761ull) >> 8) & 0xFFu) / 255.0f;
		const auto [it, added] = m_breathClock.try_emplace(walkerId, phase * 3.0f);
		it->second -= dt;
		if (added || it->second > 0.0f)
			return;
		it->second = 2.8f + phase;
		const float fx = std::sin(yaw), fz = std::cos(yaw);
		const engine::math::Vec3 mouth{ feet.x + fx * mouthForwardM, feet.y + heightM, feet.z + fz * mouthForwardM };
		const float wind = 0.06f * m_weatherSystem.WindSpeed();
		(void)m_particles.Spawn("breath", mouth, std::clamp(heightM / 1.58f, 0.5f, 1.5f),
			engine::math::Vec3{ fx * 0.55f + wind * m_weatherSystem.WindDirX(), 0.0f, fz * 0.55f + wind * m_weatherSystem.WindDirZ() });
	}

	void Engine::UpdateSnowLife(float dt)
	{
		m_snowTracks.Tick(dt);
		const engine::math::Vec3 player = m_characterController.GetPosition();
		if (m_weatherSystem.SnowCoverAt(player.y) <= 0.05f && m_weatherSystem.SnowAmount(player.y) <= 0.05f)
			return;
		if (m_breathClock.size() > 512u)
			m_breathClock.clear(); // entités parties depuis longtemps
		constexpr float kReachM = 30.0f; // au-delà, un pas et un souffle ne se voient plus
		const engine::client::UIModel& model = m_uiModelBinding.GetModel();
		const auto isNear = [&player](float x, float z) { return std::hypot(x - player.x, z - player.z) < kReachM; };
		if ((model.playerStats.stateFlags & 1u) == 0u)
			BreatheAndWalk(0u, { player.x, player.y - 0.9f, player.z }, m_avatarYaw, 1.58f, 0.18f,
				m_characterController.IsGrounded() && !m_characterController.IsInWater() && m_aboardBoatEntityId == 0u, 0.72f, 0.28f, dt);
		for (const engine::client::UIRemoteEntity& re : model.remoteEntities)
		{
			const bool isPlayer = re.playerClientId != 0u;
			if ((re.stateFlags & 1u) != 0u || (!isPlayer && (re.archetypeId == 0u
				|| re.archetypeId >= engine::server::kGatheringNodeArchetypeBase || engine::server::IsBoatArchetype(re.archetypeId))))
				continue;
			float x = re.positionX, y = re.positionY, z = re.positionZ, yaw = re.yawRadians;
			if (const auto it = m_remoteSmoothed.find(re.entityId); it != m_remoteSmoothed.end() && it->second.valid)
			{
				x = it->second.x; y = it->second.y; z = it->second.z; yaw = it->second.yaw;
			}
			if (!isNear(x, z))
				continue;
			const engine::math::Vec3 feet{ x, ResolveRemoteDisplayCenterY(isPlayer, y, x, z, re.stateFlags) - 0.9f, z };
			const engine::client::CreatureAppearance* look = isPlayer ? nullptr : m_creatureCatalog.Find(re.archetypeId);
			const uint64_t id = static_cast<uint64_t>(re.entityId) + 1u;
			if (look != nullptr && !look->propModel.empty())
			{
				// Objet mobile : les animaux marchent et respirent, pas les chariots.
				const auto pit = m_entityProps.find(look->propModel);
				if (!look->animal || pit == m_entityProps.end() || !pit->second.loaded)
					continue;
				const float top = EntityHeight(re);
				BreatheAndWalk(id, feet, yaw, 0.75f * top, 0.8f * pit->second.boundRadius * look->scale, true,
					std::clamp(0.45f * top, 0.2f, 0.7f), std::clamp(0.11f * top, 0.05f, 0.18f), dt);
				continue;
			}
			const float scale = look != nullptr ? std::clamp(look->scale, 0.3f, 4.0f) : 1.0f;
			BreatheAndWalk(id, feet, yaw, 1.58f * scale, 0.18f * scale, true, 0.72f * scale, 0.28f * scale, dt);
		}
		// PNJ fixes des villes : ils ne marchent pas, mais respirent.
		for (size_t i = 0; i < m_interactables.size(); ++i)
		{
			const InteractableEntity& e = m_interactables[i];
			std::string gender;
			if (!isNear(e.position.x, e.position.z) || !IsSkinnedInteractableNpc(e, gender))
				continue;
			const float y = SampleGroundHeight(e.position.x, e.position.z) + e.groundOffset;
			BreatheAndWalk(0x8000000000000000ull | i, { e.position.x, y, e.position.z }, e.meshYawDeg * 3.14159265f / 180.0f,
				1.58f, 0.18f, false, 0.72f, 0.28f, dt);
		}
	}

	float Engine::EntityHeight(const engine::client::UIRemoteEntity& re) const
	{
		const engine::client::CreatureAppearance* look = re.playerClientId != 0u ? nullptr : m_creatureCatalog.Find(re.archetypeId);
		if (look == nullptr)
			return 1.8f;
		if (!look->propModel.empty())
			if (const auto it = m_entityProps.find(look->propModel); it != m_entityProps.end() && it->second.loaded)
				return std::max(0.3f, (it->second.boundCenterY + it->second.boundRadius) * look->scale);
		return 1.8f * std::clamp(look->scale, 0.3f, 4.0f);
	}

	void Engine::LogSlowFrame(float dt, bool inGame)
	{
		// Durée réelle, et non le pas lissé : moyenne de deux images (Time::RawPairSeconds).
		const float ms = static_cast<float>(m_time.RawPairSeconds() * 1000.0);
		// Image longue : plus de 25 ms et au moins 1,6 fois la durée habituelle.
		const float usual = m_frameUsualMs;
		m_frameUsualMs += (std::min(ms, 100.0f) - m_frameUsualMs) * 0.02f;
		if (!inGame)
			return;
		m_slowFrameAgeS += dt;
		if (ms > 25.0f && ms > 1.6f * usual)
		{
			++m_slowFrameCount;
			m_slowFrameMaxMs = std::max(m_slowFrameMaxMs, ms);
			m_slowFrameWeatherMs = std::max(m_slowFrameWeatherMs, m_weatherUpdateMs);
		}
		if (m_slowFrameCount == 0u || m_slowFrameAgeS < 1.0f)
			return;
		LOG_INFO(Core, "[Perf] saccade : {} image(s) longue(s) en {:.0f} s, max {:.0f} ms (habituel {:.0f} ms, meteo {:.2f} ms)",
			m_slowFrameCount, m_slowFrameAgeS, m_slowFrameMaxMs, usual, m_slowFrameWeatherMs);
		m_slowFrameCount = 0u;
		m_slowFrameMaxMs = m_slowFrameWeatherMs = m_slowFrameAgeS = 0.0f;
	}

	void Engine::UpdateWeather(float dt, const engine::render::Camera& camera, bool inGame)
	{
		const auto updateStart = std::chrono::steady_clock::now();
		LogSlowFrame(dt, inGame); // durée de l'image précédente, avec le temps de météo mesuré alors
		const engine::client::UIModel& model = m_uiModelBinding.GetModel();
		if (model.weatherRevision != m_weatherRevisionApplied)
		{
			m_weatherRevisionApplied = model.weatherRevision;
			ApplyServerWeather(model.weather);
		}
		if (inGame)
			UpdateWeatherDesert(dt);
		// METEO.3 : heure (type de brouillard) et brume d'un matin calme de beau temps. Jamais sur le
		// désert, ni dans le froid, ni sous terre, ni sur la Lune.
		const engine::render::DayNightCycle::State& clock = m_dayNight.GetState();
		const bool mistyLand = m_cellWorld && m_activeCellMap == engine::world::cells::CellMap::Royaumes && !m_weatherInDesert
			&& m_weatherSystem.SnowLine() > m_characterController.GetPosition().y && m_weatherSystem.WindSpeed() < 6.5f;
		m_weatherSystem.SetFogContext(clock.timeOfDay, mistyLand ? engine::render::ClearMorningMist(clock.timeOfDay, clock.gameDay) : 0.0f);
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

		// Abri : utile tant qu'il tombe quelque chose, que le sol est mouillé ou couvert de neige.
		const bool falling = m_weatherSystem.RainAmount(camera.position.y) + m_weatherSystem.SnowAmount(camera.position.y)
			+ m_weatherSystem.SandAmount() > 0.001f;
		const bool onGround = m_weatherSystem.Wetness() + m_weatherSystem.SnowCoverAll() + m_weatherSystem.SnowCoverHigh() > 0.003f;
		UpdateWeatherShelter(dt, camera.position, inGame && (falling || onGround));
		if (inGame)
			UpdateSnowLife(dt);
		UpdateMist(dt, inGame);
		const engine::math::Vec3 player = m_characterController.GetPosition();
		const bool sheltered = falling && m_weatherShelter.IsSheltered(player.x, player.y + 0.8f, player.z);
		m_weatherShelteredAmount += ((sheltered ? 1.0f : 0.0f) - m_weatherShelteredAmount) * (1.0f - std::exp(-dt / 0.6f));

		// Tonnerre : suit son éclair de 1 à 5 s.
		if (m_weatherSystem.ConsumeThunder() && inGame && m_audioEngine.IsDeviceReady())
			m_audioEngine.Play2D("amb_thunder");
		m_weatherUpdateMs = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - updateStart).count();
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
		// METEO.2 : plancher relevé, la pluie et la neige étaient invisibles la nuit.
		constexpr float kNightDrop[3] = { 0.070f, 0.078f, 0.095f };
		for (int i = 0; i < 3; ++i)
			fx.ubo.light[i] = std::max((0.60f * dn.skyHorizon[i] + 0.10f * dn.lightColor[i]) * overcast, kNightDrop[i]) + 0.8f * flash;
		// Angle d'un pixel (rad) : hauteur du champ divisée par la hauteur de l'écran.
		const float projY = std::fabs(out.projMatrix.m[5]);
		const float height = static_cast<float>(std::max(1u, m_vkSwapchain.GetExtent().height));
		fx.ubo.light[3] = projY > 1e-4f ? 2.0f / (projY * height) : 0.001f;

		const float share = inGame && m_cfg.GetBool("render.weather.enabled", true) ? 1.0f : 0.0f;
		fx.ubo.amounts[0] = share * m_weatherSystem.RainAmount(cam.position.y);
		fx.ubo.amounts[1] = share * m_weatherSystem.SnowAmount(cam.position.y);
		fx.ubo.amounts[2] = share * m_weatherSystem.SandAmount();
		fx.ubo.amounts[3] = fx.ubo.amounts[0];
		FillAir(fx.ubo, share > 0.0f);
		FillWeatherGround(out, inGame);
		if (fx.ubo.amounts[0] + fx.ubo.amounts[1] + fx.ubo.amounts[2] > 0.0f || fx.ground.ground[1] > 0.0f)
			fx.shelter = m_weatherShelter;
		if (inGame)
			m_particles.Build(cam.position, fx.particles);
		else
			fx.particles.clear();

		FillInteriorProbe(out);
	}

	void Engine::FillWeatherGround(RenderState& out, bool inGame)
	{
		WeatherFxFrame& fx = out.weatherFx;
		engine::render::WeatherGroundHeader g{};
		fx.prints.clear();
		// À ciel ouvert seulement : ni la Lune, ni les Enfers, ni les donjons (carte Intérieurs).
		const bool openSky = !m_cellWorld || m_activeCellMap == engine::world::cells::CellMap::Royaumes;
		if (inGame && openSky && m_cfg.GetBool("render.weather.enabled", true))
		{
			g.snow[0] = m_weatherSystem.SnowCoverAll();
			g.snow[1] = m_weatherSystem.SnowCoverHigh();
			g.snow[2] = m_weatherSystem.SnowLine();
			g.snow[3] = std::max(1.0f, m_weatherSystem.SnowBand());
			g.ground[0] = CurrentWetness();
			g.ground[1] = g.snow[0] + g.snow[1] + g.ground[0] > 0.003f ? 1.0f : 0.0f;
			// Motif des plaques et des flaques fixe dans le monde malgré l'origine flottante.
			g.ground[2] = static_cast<float>(std::fmod(m_renderFrame.OriginX(), 4096.0));
			g.ground[3] = static_cast<float>(std::fmod(m_renderFrame.OriginZ(), 4096.0));
			WeatherSky(g.sky);
			FillMist(g);
			g.grid[0] = m_weatherShelter.OriginX();
			g.grid[1] = m_weatherShelter.OriginZ();
			g.grid[2] = engine::render::WeatherShelter::kCellM;
			// Aucune carte encore calculée : tout est dehors.
			g.grid[3] = m_weatherShelterX < 1.0e8f ? static_cast<float>(engine::render::WeatherShelter::kSize) : 0.0f;
			if (m_snowTracks.Count() > 0u && g.grid[3] > 0.0f)
			{
				m_snowTracks.Build(g.grid[0], g.grid[1], fx.prints, fx.printCells);
				g.extra[0] = fx.prints.empty() ? 0.0f : 1.0f;
			}
		}
		fx.ground = g;
	}

	void Engine::WeatherSky(float outRgbShare[4]) const
	{
		// Ciel couvert : gris plus ou moins sombre selon le temps, d'après la clarté de l'horizon.
		const float y = m_characterController.GetPosition().y;
		const engine::render::DayNightCycle::State& dn = m_dayNight.GetState();
		const float base = 0.2126f * dn.skyHorizon[0] + 0.7152f * dn.skyHorizon[1] + 0.0722f * dn.skyHorizon[2];
		struct Veil { float share; float rgb[3]; };
		const Veil veils[5] = {
			{ 0.82f * std::min(1.0f, 1.3f * m_weatherSystem.RainAmount(y)) * (1.0f - m_weatherSystem.StormAmount()), { 0.66f, 0.69f, 0.74f } },
			{ 0.96f * m_weatherSystem.StormAmount(), { 0.36f, 0.38f, 0.43f } },
			{ 0.88f * std::min(1.0f, 1.3f * m_weatherSystem.SnowAmount(y)), { 0.86f, 0.90f, 0.97f } },
			{ 0.95f * m_weatherSystem.FogAmount(), { 0.82f, 0.85f, 0.88f } },
			{ 0.92f * m_weatherSystem.SandAmount(), { 0.92f, 0.68f, 0.42f } } };
		float total = 0.0f, share = 0.0f, rgb[3] = { 0.0f, 0.0f, 0.0f };
		for (const Veil& v : veils)
		{
			total += v.share;
			share = std::max(share, v.share);
			for (int i = 0; i < 3; ++i)
				rgb[i] += v.share * v.rgb[i];
		}
		// MET-13 : gris neutre, et non bleu ; l'exposition de nuit en faisait un ciel bleu vif.
		constexpr float kNight[3] = { 0.0125f, 0.0129f, 0.0140f };
		const float flash = m_weatherSystem.LightningFlash();
		for (int i = 0; i < 3; ++i)
			outRgbShare[i] = total > 0.0f ? std::max(base * rgb[i] / total, kNight[i]) + 0.35f * flash : 0.0f;
		outRgbShare[3] = std::clamp(share, 0.0f, 1.0f);
	}

	float Engine::WeatherSunFactor() const
	{
		const float y = m_characterController.GetPosition().y;
		const float hidden = std::max({ 0.92f * m_weatherSystem.StormAmount(), 0.80f * std::min(1.0f, 1.3f * m_weatherSystem.RainAmount(y)),
			0.72f * std::min(1.0f, 1.3f * m_weatherSystem.SnowAmount(y)), 0.88f * m_weatherSystem.FogAmount(), 0.75f * m_weatherSystem.SandAmount() });
		// La nuit, la lune déjà faible est moins cachée : le joueur doit encore se repérer.
		const float day = std::clamp(m_dayNight.GetState().dayFactor * 4.0f, 0.0f, 1.0f);
		return 1.0f - hidden * (0.55f + 0.45f * day);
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
		// METEO.2 : effet plus franc dès les intensités moyennes (1 − (1 − k)²), portées raccourcies.
		const auto strong = [](float k) { k = std::clamp(k, 0.0f, 1.0f); return 1.0f - (1.0f - k) * (1.0f - k); };
		const float fog = strong(m_weatherSystem.FogAmount());
		const float sand = strong(m_weatherSystem.SandAmount());
		const float snow = m_weatherSystem.SnowAmount(y);
		const float rain = m_weatherSystem.RainAmount(y);
		float end = toward(range.endM, 50.0f, fog);
		end = std::min(end, toward(range.endM, 65.0f, sand));
		end = std::min(end, toward(range.endM, 140.0f, snow));
		end = std::min(end, toward(range.endM, 320.0f, rain));
		// Dans une salle close, l'air reste clair.
		end += (range.endM - end) * std::clamp(m_ambianceDarkness, 0.0f, 1.0f);
		const float ratio = end / range.endM;
		range.startM *= ratio * ratio;
		// MET-10 : le personnage suivi (caméra à 4 ou 5 m) et ses pieds ne sont plus grisés.
		if (ratio < 0.999f)
			range.startM = std::max(range.startM, std::min(7.0f, 0.2f * end));
		range.endM = end;
		// Le bas du ciel et l'eau rejoignent la brume, sinon l'horizon ressort net derrière elle.
		range.highHaze = std::max(range.highHaze, 0.95f * std::clamp(1.0f - ratio, 0.0f, 1.0f));
		return range;
	}
}
