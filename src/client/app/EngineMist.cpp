// METEO.3 (02/01/2027) — brume du matin, nappes et brume des lacs de forêt, côté moteur.
//
// Le type de brouillard est choisi par WeatherSystem (heure, intensité annoncée par le shard) ;
// ce fichier en donne les paramètres à lighting.frag (GroundMist). Vers l'aube, il cherche le lac
// entouré d'arbres le plus proche et en donne le contour à weather_fx.frag (METEO.4), qui y dessine
// une nappe continue, comme les bourrasques de sable. Doc : docs/meteo/METEO.3_brouillards.md.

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
		/// Distance au bord du lac sous laquelle sa brume est dessinée.
		constexpr float kLakeMistReachM = 150.0f;
		constexpr float kLakeMistFadeS = 6.0f;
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
		bool lake = false;
		if (share > 0.01f && m_clientWaterScene)
		{
			m_mistLakeTimer -= dt;
			if (m_mistLakeTimer <= 0.0f)
			{
				m_mistLakeTimer = 4.0f;
				m_mistLakeFound = FindMistLake(player);
			}
			lake = m_mistLakeFound;
		}
		else
			m_mistLakeTimer = 0.0f;
		// La brume se lève et se dissipe en douceur ; le contour du dernier lac reste jusqu'au bout.
		const float target = lake ? share : 0.0f;
		const float step = dt / kLakeMistFadeS;
		m_mistLakeAmount += std::clamp(target - m_mistLakeAmount, -step, step);

		// Bourrasques de sable : sens du vent figé au début de la tempête, sinon tout le motif
		// pivoterait autour de l'origine à chaque changement de vent.
		if (m_weatherSystem.SandAmount() <= 0.003f)
		{
			const float wx = m_weatherSystem.WindDirX(), wz = m_weatherSystem.WindDirZ();
			const float len = std::hypot(wx, wz);
			m_sandDir[0] = len > 1e-3f ? wx / len : 1.0f;
			m_sandDir[1] = len > 1e-3f ? wz / len : 0.0f;
			m_sandTravel = 0.0f;
		}
		else
			m_sandTravel = std::fmod(m_sandTravel + std::max(6.0f, m_weatherSystem.WindSpeed()) * dt, kDriftWrapM);
	}

	bool Engine::FindMistLake(const engine::math::Vec3& player)
	{
		static thread_local std::vector<size_t> nearLakes;
		static thread_local std::vector<ScatterLayer> layers;
		static thread_local std::vector<uint32_t> items;
		m_terrainCollider.LakesNear(player.x, player.z, kLakeMistReachM, nearLakes);
		if (nearLakes.empty())
			return false;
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
		// Le plus proche par sa rive ; un seul à la fois.
		float best = 1.0e9f;
		for (const size_t index : nearLakes)
		{
			const engine::world::water::LakeInstance& lake = m_clientWaterScene->lakes[index];
			if (!engine::render::IsForestLake(lake, forest, tree))
				continue;
			float cx = 0.0f, cz = 0.0f;
			for (const engine::math::Vec3& p : lake.polygon) { cx += p.x; cz += p.z; }
			cx /= static_cast<float>(lake.polygon.size());
			cz /= static_cast<float>(lake.polygon.size());
			float radii[32], mean = 0.0f;
			engine::render::LakeShoreRadii(lake.polygon, cx, cz, radii);
			for (const float v : radii) mean += v / 32.0f;
			const float d = std::hypot(player.x - cx, player.z - cz) - mean;
			if (d >= best)
				continue;
			best = d;
			m_mistLakeCenter[0] = cx;
			m_mistLakeCenter[1] = cz;
			m_mistLakeLevelY = lake.waterLevelY;
			std::memcpy(m_mistLakeRadii, radii, sizeof(radii));
		}
		return best < 1.0e9f;
	}

	void Engine::MistColor(float outRgb[3]) const
	{
		// Gris clair d'après l'horizon, à peine teinté par lui ; sombre la nuit.
		const engine::render::DayNightCycle::State& dn = m_dayNight.GetState();
		const float lum = 0.2126f * dn.skyHorizon[0] + 0.7152f * dn.skyHorizon[1] + 0.0722f * dn.skyHorizon[2];
		for (int i = 0; i < 3; ++i)
			outRgb[i] = std::max(0.86f * (0.75f * lum + 0.25f * dn.skyHorizon[i]), 0.016f);
	}

	void Engine::FillAir(engine::render::WeatherFxUbo& u, bool inGame) const
	{
		u.lake[0] = m_mistLakeCenter[0];
		u.lake[1] = m_mistLakeCenter[1];
		u.lake[2] = m_mistLakeLevelY;
		u.lake[3] = inGame ? m_mistLakeAmount : 0.0f;
		std::memcpy(u.lakeRadii, m_mistLakeRadii, sizeof(u.lakeRadii));
		MistColor(u.lakeColor);
		u.sandDir[0] = m_sandDir[0];
		u.sandDir[1] = m_sandDir[1];
		u.sandDir[2] = m_sandTravel;
		u.sandDir[3] = m_mistGroundY;
		const engine::render::DayNightCycle::State& dn = m_dayNight.GetState();
		const float lum = 0.2126f * dn.skyHorizon[0] + 0.7152f * dn.skyHorizon[1] + 0.0722f * dn.skyHorizon[2];
		constexpr float kSand[3] = { 0.96f, 0.68f, 0.39f };
		for (int i = 0; i < 3; ++i)
			u.sandColor[i] = std::max(lum, 0.018f) * kSand[i];
		// Salle de l'Oracle : dans le désert, mais close. Même règle que la brume (ApplyWeatherToFog).
		u.sandColor[3] = 1.0f - std::clamp(m_ambianceDarkness, 0.0f, 1.0f);
	}

	void Engine::FillMist(engine::render::WeatherGroundHeader& g) const
	{
		g.mist[0] = m_weatherSystem.MistAmount();
		g.mist[1] = m_mistGroundY;
		g.mist[2] = m_weatherSystem.FogBankAmount();
		g.mist[3] = std::clamp(m_weatherSystem.FogAmount(), 0.0f, 1.0f);
		g.mistDrift[0] = m_mistDrift[0];
		g.mistDrift[1] = m_mistDrift[1];
		MistColor(g.mistColor);
	}
}
