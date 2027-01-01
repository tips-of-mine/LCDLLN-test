// Rendu naturel (12/12/2026) — ambiance visuelle par biome et réglages de tonemapping.
// Ambiance : src/client/render/VisualMood.h ; courbes : src/client/render/ToneCurves.h.
// Documentation : docs/rendu/RENDU_NATUREL.md.

#include "src/client/app/Engine.h"

#include "src/client/audio/Ambience.h"
#include "src/client/render/ToneCurves.h"
#include "src/shared/core/Log.h"
#include "src/shared/world/WorldCells.h"

#include <algorithm>
#include <string>

namespace engine
{
	namespace
	{
		/// Ambiance d'une famille de biomes du lore (légende du world_master).
		engine::render::MoodKind MoodOfBiome(engine::audio::BiomeFamily fam)
		{
			using engine::audio::BiomeFamily;
			using engine::render::MoodKind;
			switch (fam)
			{
			case BiomeFamily::Forest:       return MoodKind::Forest;
			case BiomeFamily::Desert:       return MoodKind::Desert;
			case BiomeFamily::Mountain:     return MoodKind::Mountain;
			case BiomeFamily::SnowMountain: return MoodKind::Snow;
			case BiomeFamily::Swamp:        return MoodKind::Swamp;
			case BiomeFamily::Coast:        return MoodKind::Coast;
			case BiomeFamily::Plain:
			case BiomeFamily::Unknown:
			default:                        return MoodKind::Plain;
			}
		}

	}

	void Engine::UpdateVisualMood(float dt, bool inGame)
	{
		using engine::render::MoodGrade;
		using engine::render::MoodKind;
		namespace cells = engine::world::cells;

		const bool enabled = inGame && m_cfg.GetBool("render.mood.enabled", true);
		MoodGrade target{}; // neutre hors jeu ou désactivé
		if (enabled)
		{
			// Cible recalculée deux fois par seconde : le fondu fait le reste.
			m_visualMoodTimer -= dt;
			if (m_visualMoodTimer <= 0.0f)
			{
				m_visualMoodTimer = 0.5f;
				MoodKind kind = MoodKind::Plain;
				if (m_cellWorld && m_activeCellMap == cells::CellMap::Enfers)
					kind = MoodKind::Hell;
				else if (m_cellWorld && m_activeCellMap == cells::CellMap::Lune)
					kind = MoodKind::Moon;
				else if (m_cellWorld && m_activeCellMap == cells::CellMap::Interieurs)
					kind = MoodKind::Interior;
				else if (m_cellWorld)
				{
					// Biome du lore sous le joueur (même grille que les ambiances sonores).
					const engine::math::Vec3 pos = m_characterController.GetPosition();
					const double gx = m_renderFrame.ToGlobalX(pos.x);
					const double gz = m_renderFrame.ToGlobalZ(pos.z);
					const cells::CellCoord cell = cells::CellFromPosition(gx, gz);
					const cells::CellPoint mn = cells::CellMinCorner(cell);
					for (const CellRenderTile& tile : m_cellTiles)
					{
						if (tile.cell.n != cell.n || tile.cell.e != cell.e)
							continue;
						const char code = engine::audio::BiomeAt(tile.biomeGrid, tile.biomeGridSize, gx, gz, mn.x, mn.z, cells::kCellSizeMeters);
						kind = MoodOfBiome(engine::audio::BiomeFamilyOf(code));
						break;
					}
				}
				// Réglage de test : forcer une ambiance (nom de MoodName, ex. « desert »).
				const std::string forced = m_cfg.GetString("render.mood.force", "");
				if (!forced.empty())
					for (uint8_t k = 0; k < static_cast<uint8_t>(MoodKind::Count); ++k)
						if (forced == engine::render::MoodName(static_cast<MoodKind>(k)))
							kind = static_cast<MoodKind>(k);
				if (kind != m_visualMoodKind)
					LOG_INFO(Render, "[VisualMood] ambiance -> {}", engine::render::MoodName(kind));
				m_visualMoodKind = kind;
			}
			target = engine::render::MoodGradeFor(m_visualMoodKind);
			target = engine::render::ApplyRain(target, CurrentRainAmount());
			// METEO.2 — neige (qui tombe ou au sol) froide, orage sombre de jour. Une salle close
			// n'est pas concernée.
			{
				const float outside = 1.0f - std::clamp(m_ambianceDarkness, 0.0f, 1.0f);
				const float y = m_characterController.GetPosition().y;
				target = engine::render::ApplySnow(target, outside * std::max(m_weatherSystem.SnowAmount(y), 0.6f * CurrentSnowCover()));
				target = engine::render::ApplyStorm(target, outside * m_weatherSystem.StormAmount(),
					std::clamp(m_dayNight.GetState().dayFactor * 4.0f, 0.0f, 1.0f));
			}
			// METEO.1 — tempête de sable : lumière ocre, contraste écrasé.
			if (const float sand = m_weatherSystem.SandAmount(); sand > 0.0f)
			{
				target.filter[0] *= 1.0f + 0.06f * sand;
				target.filter[1] *= 1.0f - 0.05f * sand;
				target.filter[2] *= 1.0f - 0.28f * sand;
				target.contrast *= 1.0f - 0.12f * sand;
			}
			target = engine::render::ScaleMood(target, static_cast<float>(m_cfg.GetDouble("render.mood.strength", 1.0)));
		}
		const float tau = static_cast<float>(m_cfg.GetDouble("render.mood.transition_s", 4.0));
		m_visualMood = engine::render::LerpMood(m_visualMood, target, engine::render::MoodBlendFactor(dt, tau));
	}

	void Engine::FillNaturalTonemap(engine::render::TonemapPass::TonemapParams& tp)
	{
		// Courbe : AgX par défaut ; « aces » rétablit exactement le rendu d'avant.
		const std::string curve = m_cfg.GetString("render.tonemap.curve", "agx");
		const bool agx = (curve != "aces");
		tp.curve = agx ? 1.0f : 0.0f;
		// Playtest RND-03 / ORH-12 (20/12/2026 soir, image délavée de jour) : look AgX un peu plus
		// contrasté (1,1 -> 1,2) et saturé (1,2 -> 1,3) ; le gris moyen reste recalé (agxMatch).
		const float power = std::clamp(static_cast<float>(m_cfg.GetDouble("render.tonemap.agx_power", 1.2)), 0.5f, 2.0f);
		const float sat   = std::clamp(static_cast<float>(m_cfg.GetDouble("render.tonemap.agx_saturation", 1.3)), 0.0f, 2.0f);
		if (agx && (power != m_agxMatchPower || sat != m_agxMatchSat))
		{
			m_agxMatchPower = power;
			m_agxMatchSat = sat;
			m_agxMatchValue = engine::render::tone::AgxExposureMatch(power, sat);
		}
		tp.agxMatch = agx ? m_agxMatchValue : 1.0f;
		tp.look[0] = power;
		tp.look[1] = sat;

		// Étalonnage de l'ambiance (fondu par UpdateVisualMood ; neutre hors jeu).
		const engine::render::MoodGrade& m = m_visualMood;
		tp.look[2] = std::clamp(m.vignette, 0.0f, 1.0f);
		tp.look[3] = 1.0f;
		tp.filterSat[0] = m.filter[0];
		tp.filterSat[1] = m.filter[1];
		tp.filterSat[2] = m.filter[2];
		// METEO.2 — un éclair éclaire toute l'image, ciel compris (invisible de plein jour sinon).
		// Éclat unique et doux (WeatherSystem), atténué sous un toit, nul dans une salle close.
		if (const float flash = m_weatherSystem.LightningFlash(); flash > 0.0f)
			for (int i = 0; i < 3; ++i)
				tp.filterSat[i] *= 1.0f + 0.75f * flash * (1.0f - 0.6f * m_weatherShelteredAmount)
					* (1.0f - std::clamp(m_ambianceDarkness, 0.0f, 1.0f));
		tp.filterSat[3] = m.saturation;
		tp.shadowTint[0] = m.shadowTint[0];
		tp.shadowTint[1] = m.shadowTint[1];
		tp.shadowTint[2] = m.shadowTint[2];
		tp.shadowTint[3] = std::clamp(m.shadowTintAmount, 0.0f, 1.0f);
		tp.tone[0] = std::clamp(m.contrast, 0.5f, 1.5f);
		const VkExtent2D ext = m_vkSwapchain.GetExtent();
		tp.tone[1] = (ext.height > 0) ? static_cast<float>(ext.width) / static_cast<float>(ext.height) : 1.0f;
	}
}
