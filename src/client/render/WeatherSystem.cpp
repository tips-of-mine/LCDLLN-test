// METEO.1 — voir WeatherSystem.h.
#include "src/client/render/WeatherSystem.h"

#include "src/shared/core/Log.h"

#include <algorithm>
#include <cmath>

namespace engine::render
{
	namespace
	{
		constexpr float kPi = 3.14159265359f;
		constexpr float kMinStrikeGapS = 12.0f;
		constexpr float kMaxStrikeGapS = 40.0f;

		/// Rapproche \p value de \p target d'au plus \p step.
		void Approach(float& value, float target, float step)
		{
			value = value < target ? std::min(target, value + step) : std::max(target, value - step);
		}

		float SmoothStep(float a, float b, float x)
		{
			const float t = std::clamp((x - a) / std::max(b - a, 1e-4f), 0.0f, 1.0f);
			return t * t * (3.0f - 2.0f * t);
		}
	}

	void WeatherSystem::Init(const WeatherConfig& config)
	{
		*this = WeatherSystem{};
		m_cfg = config;
		LOG_INFO(Render, "[WeatherSystem] Init OK (fondu={:.0f}s, eclairs={})", config.transitionDuration, config.lightning);
	}

	void WeatherSystem::SetWeather(WeatherState target, float strength, bool immediate)
	{
		m_strength = std::clamp(strength, 0.0f, 1.0f);
		if (target != m_target)
		{
			// Changement pendant un fondu : repartir de l'état le plus présent à l'écran.
			if (m_intensity >= 0.5f)
				m_current = m_target;
			m_target = target;
			m_intensity = 0.0f;
			LOG_INFO(Render, "[WeatherSystem] temps -> {} (intensite {:.2f})", static_cast<int>(target), m_strength);
		}
		if (immediate)
		{
			m_current = m_target;
			m_intensity = 1.0f;
			Tick(1.0e6f);
			m_wetness = std::max(m_precipitation * (1.0f - m_forcedSnow), 0.0f);
			m_flash = 0.0f;
			m_strikeAgeS = 10.0f;
			m_nextStrikeS = kMinStrikeGapS;
			m_thunderInS = -1.0f;
			m_thunderReady = false;
		}
	}

	void WeatherSystem::SetWind(float speedMps, float yawRad, bool immediate)
	{
		m_windSpeedTarget = std::clamp(std::isfinite(speedMps) ? speedMps : 0.0f, 0.0f, 40.0f);
		m_windYawTarget = std::isfinite(yawRad) ? yawRad : 0.0f;
		if (immediate)
		{
			m_windSpeed = m_windSpeedTarget;
			m_windYaw = m_windYawTarget;
		}
	}

	FogType FogTypeFor(float hour, float strength)
	{
		if (hour >= 5.0f && hour < 9.0f)
			return FogType::Morning;
		return strength < kThickFogStrength ? FogType::Banks : FogType::Thick;
	}

	float ClearMorningMist(float hour, int64_t gameDay)
	{
		// Tirage par jour de jeu (mélange d'entiers) : même matin brumeux pour tout le monde.
		uint64_t h = static_cast<uint64_t>(gameDay) * 0x9E3779B97F4A7C15ull;
		h ^= h >> 29;
		h *= 0xBF58476D1CE4E5B9ull;
		h ^= h >> 32;
		if ((h & 1u) != 0u)
			return 0.0f;
		return 0.60f * SmoothStep(4.8f, 5.6f, hour) * (1.0f - SmoothStep(7.3f, 8.5f, hour));
	}

	float LakeMistShare(float hour, uint8_t season, float calm)
	{
		constexpr uint8_t kSummer = 2u, kWinter = 4u; // engine::world::weather::Season
		if (season == kSummer || season == kWinter)
			return 0.0f;
		return SmoothStep(5.0f, 5.8f, hour) * (1.0f - SmoothStep(7.2f, 8.2f, hour)) * std::clamp(calm, 0.0f, 1.0f);
	}

	float WeatherSystem::SnowShareByAltitude(float altitudeM) const
	{
		return SmoothStep(m_snowLineM - m_cfg.snowBandM, m_snowLineM + m_cfg.snowBandM, altitudeM);
	}

	float WeatherSystem::SnowShare(float altitudeM) const
	{
		return std::max(SnowShareByAltitude(altitudeM), m_forcedSnow);
	}

	float WeatherSystem::SnowCoverAt(float altitudeM) const
	{
		return std::max(m_coverAll, m_coverHigh * SnowShareByAltitude(altitudeM));
	}

	float WeatherSystem::WindDirX() const { return std::cos(m_windYaw); }
	float WeatherSystem::WindDirZ() const { return std::sin(m_windYaw); }

	bool WeatherSystem::ConsumeThunder()
	{
		const bool ready = m_thunderReady;
		m_thunderReady = false;
		return ready;
	}

	float WeatherSystem::NextRandom()
	{
		m_rng = m_rng * 1664525u + 1013904223u;
		return static_cast<float>(m_rng >> 8) / static_cast<float>(1u << 24);
	}

	void WeatherSystem::Tick(float dt)
	{
		if (!(dt > 0.0f))
			return;
		const float step = m_cfg.transitionDuration > 0.0f ? dt / m_cfg.transitionDuration : 1.0f;
		m_intensity = std::min(1.0f, m_intensity + step);
		if (m_intensity >= 1.0f)
			m_current = m_target;

		// Cibles du temps visé. Pluie : de la bruine à l'averse ; orage : toujours fort.
		float precipitation = 0.0f, forcedSnow = m_forcedSnow, sand = 0.0f, fog = 0.0f, storm = 0.0f;
		float mist = 0.0f, banks = 0.0f;
		switch (m_target)
		{
		case WeatherState::Rain:      precipitation = 0.25f + 0.50f * m_strength; forcedSnow = 0.0f; break;
		case WeatherState::Snow:      precipitation = 0.30f + 0.70f * m_strength; forcedSnow = 1.0f; break;
		case WeatherState::Storm:     precipitation = 0.70f + 0.30f * m_strength; forcedSnow = 0.0f; storm = 1.0f; fog = 0.15f; break;
		case WeatherState::Fog:
			switch (FogTypeFor(m_hour, m_strength))
			{
			case FogType::Morning: mist = 0.70f + 0.30f * m_strength; fog = 0.10f; break;
			case FogType::Banks:   banks = 0.60f + 0.55f * m_strength; mist = 0.25f; fog = 0.20f; break;
			case FogType::Thick:   fog = 0.40f + 0.60f * m_strength; banks = 0.35f; break;
			}
			break;
		case WeatherState::Clear:     mist = m_clearMist; break;
		case WeatherState::Sandstorm: sand = 0.40f + 0.60f * m_strength; break;
		default: break; // fin de neige : forcedSnow gardé, sinon elle finirait en pluie
		}
		// Rien ne tombe encore : la nature des précipitations se choisit d'un coup, avant la
		// première goutte. En cours de chute, la neige devient pluie (ou l'inverse) en fondu.
		if (m_precipitation <= 0.0f)
			m_forcedSnow = m_target == WeatherState::Snow ? 1.0f : 0.0f;
		else
			Approach(m_forcedSnow, forcedSnow, step);
		Approach(m_precipitation, precipitation, step);
		Approach(m_sand, sand, step);
		Approach(m_fog, fog, step);
		Approach(m_storm, storm, step);
		Approach(m_mist, mist, step);
		Approach(m_banks, std::min(1.0f, banks), step);

		const float wetTarget = std::min(1.0f, m_precipitation * 1.35f) * (1.0f - m_forcedSnow);
		Approach(m_wetness, wetTarget, dt / std::max(wetTarget > m_wetness ? m_cfg.wetSeconds : m_cfg.drySeconds, 0.01f));

		// Neige au sol : s'accumule tant qu'il neige, fond ensuite, trois fois plus vite sous la
		// pluie. Au-dessus de la limite de neige, toute précipitation s'accumule.
		const float coverTarget = std::min(1.0f, m_precipitation * 1.35f);
		const auto cover = [&](float& value, float goal, bool rained) {
			const float seconds = goal > value ? m_cfg.snowCoverSeconds
				: m_cfg.snowMeltSeconds / (m_meltRate * (rained ? 3.0f : 1.0f));
			Approach(value, goal, dt / std::max(seconds, 0.01f));
		};
		cover(m_coverAll, coverTarget * m_forcedSnow, m_precipitation * (1.0f - m_forcedSnow) > 0.05f);
		cover(m_coverHigh, coverTarget, false);

		// Vent : vitesse en ≈ 6 s, direction par le plus court chemin.
		const float k = 1.0f - std::exp(-dt / 6.0f);
		m_windSpeed += (m_windSpeedTarget - m_windSpeed) * k;
		m_windYaw += std::remainder(m_windYawTarget - m_windYaw, 2.0f * kPi) * k;

		// Éclairs.
		m_strikeAgeS = std::min(m_strikeAgeS + dt, 10.0f);
		if (m_storm > 0.5f)
		{
			m_nextStrikeS -= dt;
			if (m_nextStrikeS <= 0.0f)
			{
				m_nextStrikeS = kMinStrikeGapS + (kMaxStrikeGapS - kMinStrikeGapS) * NextRandom();
				m_strikeAgeS = 0.0f;
				m_thunderInS = 1.0f + 4.0f * NextRandom(); // l'éclair est loin : le son arrive après
			}
		}
		if (m_thunderInS >= 0.0f)
		{
			m_thunderInS -= dt;
			if (m_thunderInS < 0.0f)
				m_thunderReady = true;
		}
		const float rise = std::clamp(m_strikeAgeS / 0.06f, 0.0f, 1.0f);
		const float fall = 1.0f - std::clamp((m_strikeAgeS - 0.06f) / 0.40f, 0.0f, 1.0f);
		m_flash = m_cfg.lightning ? rise * fall * fall : 0.0f;
	}
}
