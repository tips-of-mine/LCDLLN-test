// METEO.3 (02/01/2027) — brume du matin, nappes et brume des lacs de forêt, côté moteur.
//
// Le type de brouillard est choisi par WeatherSystem (heure, intensité annoncée par le shard) ;
// ce fichier en donne les paramètres à lighting.frag (GroundMist) et fait monter, vers l'aube, de
// fines volutes au-dessus des lacs entourés d'arbres. Doc : docs/meteo/METEO.3_brouillards.md.

#include "src/client/app/Engine.h"

#include "src/client/render/ForestLake.h"
#include "src/shared/world/WorldCells.h"
#include "src/shared/world/water/WaterSurfaces.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace engine
{
	namespace
	{
		constexpr float kLakeMistReachM = 75.0f;
		/// Volutes par seconde à pleine brume : environ 380 présentes à la fois.
		constexpr float kLakeMistPerSecond = 45.0f;
		constexpr float kDriftWrapM = 8192.0f;
	}

	char Engine::BiomeCodeAtGlobal(double gx, double gz) const
	{
		namespace cells = engine::world::cells;
		const cells::CellCoord cell = cells::CellFromPosition(gx, gz);
		const cells::CellPoint mn = cells::CellMinCorner(cell);
		for (const CellRenderTile& tile : m_cellTiles)
			if (tile.cell.n == cell.n && tile.cell.e == cell.e)
				return engine::audio::BiomeAt(tile.biomeGrid, tile.biomeGridSize, gx, gz, mn.x, mn.z, cells::kCellSizeMeters);
		return '\0';
	}

	void Engine::UpdateMist(float dt, bool inGame)
	{
		const engine::math::Vec3 player = m_characterController.GetPosition();
		// Altitude de référence : le sol sous le joueur, suivi en douceur (talus, escaliers).
		const float ground = SampleGroundHeight(player.x, player.z);
		if (std::isfinite(ground))
			m_mistGroundY = std::fabs(ground - m_mistGroundY) > 25.0f ? ground
				: m_mistGroundY + (ground - m_mistGroundY) * (1.0f - std::exp(-dt / 2.5f));
		// Les nappes avancent même par vent nul.
		const float speed = 0.35f + 0.35f * m_weatherSystem.WindSpeed();
		m_mistDrift[0] = std::fmod(m_mistDrift[0] - speed * m_weatherSystem.WindDirX() * dt, kDriftWrapM);
		m_mistDrift[1] = std::fmod(m_mistDrift[1] - speed * m_weatherSystem.WindDirZ() * dt, kDriftWrapM);

		const bool openWorld = inGame && m_cellWorld && m_activeCellMap == engine::world::cells::CellMap::Royaumes
			&& m_cfg.GetBool("render.weather.enabled", true);
		// Ni pluie, ni neige, ni vent fort : la brume ne se forme que par air calme.
		const float falling = std::max(m_weatherSystem.RainAmount(player.y) + m_weatherSystem.SnowAmount(player.y), m_weatherSystem.SandAmount());
		const float calm = (1.0f - std::clamp(4.0f * falling, 0.0f, 1.0f)) * std::clamp((9.0f - m_weatherSystem.WindSpeed()) / 3.0f, 0.0f, 1.0f)
			* (m_weatherSystem.SnowCoverAt(player.y) > 0.2f ? 0.0f : 1.0f);
		const float share = openWorld ? engine::render::LakeMistShare(m_dayNight.GetState().timeOfDay, m_serverWeather.season, calm) : 0.0f;
		if (share <= 0.01f || !m_clientWaterScene)
		{
			m_mistLakes.clear();
			m_mistLakeTimer = 0.0f;
			return;
		}
		m_mistLakeTimer -= dt;
		if (m_mistLakeTimer <= 0.0f)
		{
			m_mistLakeTimer = 4.0f;
			FindMistLakes(player);
		}
		SpawnLakeMist(dt, share, player);
	}

	void Engine::FindMistLakes(const engine::math::Vec3& player)
	{
		static thread_local std::vector<size_t> nearLakes;
		static thread_local std::vector<ScatterLayer> layers;
		static thread_local std::vector<uint32_t> items;
		m_mistLakes.clear();
		m_terrainCollider.LakesNear(player.x, player.z, kLakeMistReachM, nearLakes);
		if (nearLakes.empty())
			return;
		layers.clear();
		GatherScatterLayers(layers);
		const std::vector<std::string>& paths = m_scatterField.MeshPaths();
		for (size_t i = m_treeMesh.size(); i < paths.size(); ++i)
			m_treeMesh.push_back(paths[i].find("Tree") != std::string::npos || paths[i].find("Pine") != std::string::npos ? 1u : 0u);
		const auto forest = [this](float x, float z) {
			return engine::audio::BiomeFamilyOf(BiomeCodeAtGlobal(m_renderFrame.ToGlobalX(x), m_renderFrame.ToGlobalZ(z)))
				== engine::audio::BiomeFamily::Forest;
		};
		const auto tree = [&](float x, float z) {
			for (const ScatterLayer& layer : layers)
			{
				if (layer.field == nullptr || layer.farProxy)
					continue;
				items.clear();
				layer.field->GatherNearXZ(x - layer.offsetX, z - layer.offsetZ, 15.0f, items);
				for (const uint32_t item : items)
					if (const uint32_t mesh = layer.field->Item(item).meshId; mesh < m_treeMesh.size() && m_treeMesh[mesh] != 0u)
						return true;
			}
			return false;
		};
		for (const size_t index : nearLakes)
			if (engine::render::IsForestLake(m_clientWaterScene->lakes[index], forest, tree))
				m_mistLakes.push_back(index);
	}

	void Engine::SpawnLakeMist(float dt, float share, const engine::math::Vec3& player)
	{
		if (m_mistLakes.empty())
			return;
		const auto random = [this] {
			m_mistRng = m_mistRng * 1664525u + 1013904223u;
			return static_cast<float>(m_mistRng >> 8) / static_cast<float>(1u << 24);
		};
		m_mistSpawnDebt = std::min(m_mistSpawnDebt + kLakeMistPerSecond * share * dt, 4.0f);
		for (; m_mistSpawnDebt >= 1.0f; m_mistSpawnDebt -= 1.0f)
		{
			// Un point au hasard autour du joueur ; gardé s'il est sur l'eau d'un de ces lacs.
			const float angle = random() * 6.2831853f;
			const float radius = kLakeMistReachM * std::sqrt(random());
			const float x = player.x + std::cos(angle) * radius, z = player.z + std::sin(angle) * radius;
			for (const size_t index : m_mistLakes)
			{
				if (index >= m_clientWaterScene->lakes.size())
					continue;
				const engine::world::water::LakeInstance& lake = m_clientWaterScene->lakes[index];
				if (!engine::render::InsideLake(lake.polygon, x, z) || SampleGroundHeight(x, z) > lake.waterLevelY - 0.1f)
					continue;
				const float wind = 0.12f * m_weatherSystem.WindSpeed();
				const float yaw = random() * 6.2831853f; // par air calme, chaque volute a sa direction
				(void)m_particles.Spawn("lake_mist", { x, lake.waterLevelY + 0.5f + 0.7f * random(), z }, 0.8f + 0.5f * random(),
					{ 0.22f * std::cos(yaw) + wind * m_weatherSystem.WindDirX(), 0.0f, 0.22f * std::sin(yaw) + wind * m_weatherSystem.WindDirZ() });
				break;
			}
		}
	}

	void Engine::FillMist(engine::render::WeatherGroundHeader& g) const
	{
		g.mist[0] = m_weatherSystem.MistAmount();
		g.mist[1] = m_mistGroundY;
		g.mist[2] = m_weatherSystem.FogBankAmount();
		g.mist[3] = std::clamp(m_weatherSystem.FogAmount(), 0.0f, 1.0f);
		g.mistDrift[0] = m_mistDrift[0];
		g.mistDrift[1] = m_mistDrift[1];
		// Gris clair d'après l'horizon, à peine teinté par lui ; sombre la nuit.
		const engine::render::DayNightCycle::State& dn = m_dayNight.GetState();
		const float lum = 0.2126f * dn.skyHorizon[0] + 0.7152f * dn.skyHorizon[1] + 0.0722f * dn.skyHorizon[2];
		for (int i = 0; i < 3; ++i)
			g.mistColor[i] = std::max(0.86f * (0.75f * lum + 0.25f * dn.skyHorizon[i]), 0.016f);
	}
}
