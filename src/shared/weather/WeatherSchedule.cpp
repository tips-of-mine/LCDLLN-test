// METEO.1 — voir WeatherSchedule.h.
#include "src/shared/weather/WeatherSchedule.h"

#include "src/shared/core/Config.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <vector>

namespace engine::world::weather
{
	namespace
	{
		constexpr float kTwoPi = 6.28318530718f;
		constexpr const char* kKindKeys[kWeatherKindCount] = { "clear", "rain", "snow", "storm", "sandstorm", "fog" };
		constexpr const char* kSeasonKeys[kSeasonCount] = { "neutral", "spring", "summer", "autumn", "winter" };

		/// FNV-1a 64 bits : identique sur toutes les plateformes (std::hash ne l'est pas).
		uint64_t HashText(std::string_view text)
		{
			uint64_t h = 1469598103934665603ull;
			for (const char c : text)
			{
				h ^= static_cast<uint8_t>(c);
				h *= 1099511628211ull;
			}
			return h;
		}

		/// Mélange splitmix64.
		uint64_t Mix(uint64_t x)
		{
			x += 0x9E3779B97F4A7C15ull;
			x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
			x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
			return x ^ (x >> 31);
		}

		/// Tirage déterministe [0, 1) : \p stream distingue les usages d'un même créneau.
		float Draw(uint64_t region, uint64_t slot, uint64_t stream)
		{
			const uint64_t v = Mix(Mix(region ^ Mix(slot)) ^ stream);
			return static_cast<float>(v >> 40) / static_cast<float>(1ull << 24);
		}

		std::string Lower(std::string_view text)
		{
			std::string out(text);
			for (char& c : out)
				if (c >= 'A' && c <= 'Z')
					c = static_cast<char>(c - 'A' + 'a');
			return out;
		}
	}

	bool WeatherSchedule::LoadFromText(std::string_view json, std::string& outError)
	{
		engine::core::Config cfg;
		if (!cfg.LoadFromString(json))
		{
			outError = "JSON invalide";
			return false;
		}
		std::unordered_map<std::string, ClimateProfile> climates;
		for (size_t i = 0; cfg.Has("climates[" + std::to_string(i) + "].id"); ++i)
		{
			const std::string b = "climates[" + std::to_string(i) + "].";
			ClimateProfile c;
			c.id = cfg.GetString(b + "id", "");
			if (c.id.empty() || climates.count(c.id) != 0u)
			{
				outError = "climat sans identifiant ou en double (climates[" + std::to_string(i) + "])";
				return false;
			}
			c.label = cfg.GetString(b + "label", c.id);
			c.episodeChance = std::clamp(static_cast<float>(cfg.GetDouble(b + "episode_chance", 1.0)), 0.0f, 1.0f);
			float total = 0.0f;
			for (size_t k = 1; k < kWeatherKindCount; ++k)
			{
				c.weights[k] = std::max(0.0f, static_cast<float>(cfg.GetDouble(b + "weights." + kKindKeys[k], 0.0)));
				total += c.weights[k];
			}
			if (total <= 0.0f)
				c.episodeChance = 0.0f; // aucun temps possible : toujours clair
			for (size_t s = 0; s < kSeasonCount; ++s)
				c.snowLineM[s] = static_cast<float>(cfg.GetDouble(b + "snow_line_m." + kSeasonKeys[s], c.snowLineM[s]));
			c.windMin = std::clamp(static_cast<float>(cfg.GetDouble(b + "wind_min", 2.0)), 0.0f, 40.0f);
			c.windMax = std::clamp(static_cast<float>(cfg.GetDouble(b + "wind_max", 6.0)), c.windMin, 40.0f);
			climates.emplace(c.id, std::move(c));
		}
		if (climates.empty())
		{
			outError = "aucun climat";
			return false;
		}
		const std::string defaultClimate = cfg.GetString("default_climate", "");
		if (climates.count(defaultClimate) == 0u)
		{
			outError = "default_climate inconnu : « " + defaultClimate + " »";
			return false;
		}
		std::unordered_map<std::string, std::string> regions;
		for (size_t i = 0; cfg.Has("regions[" + std::to_string(i) + "].id"); ++i)
		{
			const std::string b = "regions[" + std::to_string(i) + "].";
			const std::string id = cfg.GetString(b + "id", "");
			const std::string climate = cfg.GetString(b + "climate", "");
			if (climates.count(climate) == 0u)
			{
				outError = "région « " + id + " » : climat inconnu « " + climate + " »";
				return false;
			}
			regions[id] = climate;
		}
		m_climates = std::move(climates);
		m_regionClimate = std::move(regions);
		m_defaultClimate = defaultClimate;
		return true;
	}

	bool WeatherSchedule::LoadFromContent(const engine::core::Config& config, std::string& outError)
	{
		const std::string path = config.GetString("paths.content", "game/data") + "/weather/weather_climates.json";
		std::ifstream in(path, std::ios::binary);
		if (!in)
		{
			outError = path + " absent";
			return false;
		}
		std::ostringstream text;
		text << in.rdbuf();
		return LoadFromText(text.str(), outError);
	}

	void WeatherSchedule::SetTiming(const WeatherTiming& timing)
	{
		m_timing.slotMs = std::max<uint64_t>(timing.slotMs, 60000ull);
		m_timing.episodeMaxMs = std::clamp<uint64_t>(timing.episodeMaxMs, 1000ull, m_timing.slotMs);
		m_timing.episodeMinMs = std::clamp<uint64_t>(timing.episodeMinMs, 1000ull, m_timing.episodeMaxMs);
	}

	const ClimateProfile& WeatherSchedule::ClimateOf(std::string_view regionId) const
	{
		static const ClimateProfile kNone = [] { ClimateProfile c; c.episodeChance = 0.0f; return c; }();
		const auto region = m_regionClimate.find(std::string(regionId));
		const auto climate = m_climates.find(region != m_regionClimate.end() ? region->second : m_defaultClimate);
		return climate != m_climates.end() ? climate->second : kNone;
	}

	float WeatherSchedule::SnowLine(const ClimateProfile& climate, Season season) const
	{
		const size_t s = static_cast<size_t>(season);
		return climate.snowLineM[s < kSeasonCount ? s : 0u];
	}

	void WeatherSchedule::FillWind(const ClimateProfile& climate, std::string_view regionId, uint64_t unixMs, WeatherSample& out) const
	{
		// Deux tirages par créneau, interpolés : le vent tourne et change doucement, sans saut
		// au changement de créneau.
		const uint64_t region = HashText(regionId);
		const uint64_t slot = unixMs / m_timing.slotMs;
		const float t = static_cast<float>(unixMs % m_timing.slotMs) / static_cast<float>(m_timing.slotMs);
		const float k = t * t * (3.0f - 2.0f * t);
		const float base = climate.windMin + (climate.windMax - climate.windMin)
			* (Draw(region, slot, 11u) * (1.0f - k) + Draw(region, slot + 1u, 11u) * k);
		// Direction : plus court chemin entre les deux angles.
		const float a = Draw(region, slot, 12u) * kTwoPi;
		float delta = Draw(region, slot + 1u, 12u) * kTwoPi - a;
		if (delta > kTwoPi * 0.5f) delta -= kTwoPi;
		if (delta < -kTwoPi * 0.5f) delta += kTwoPi;
		float yaw = a + delta * k;
		if (yaw < 0.0f) yaw += kTwoPi;
		if (yaw >= kTwoPi) yaw -= kTwoPi;
		out.windYaw = yaw;
		// Renfort (m/s) à pleine intensité.
		float gust = 0.0f;
		switch (out.kind)
		{
		case WeatherKind::Rain:      gust = 3.0f; break;
		case WeatherKind::Snow:      gust = 2.0f; break;
		case WeatherKind::Storm:     gust = 11.0f; break;
		case WeatherKind::Sandstorm: gust = 13.0f; break;
		default: break;
		}
		// Le brouillard ne tient que par vent faible.
		out.windSpeed = out.kind == WeatherKind::Fog ? std::min(base, 2.0f) : base + gust * out.intensity;
	}

	WeatherSample WeatherSchedule::At(std::string_view regionId, uint64_t unixMs, Season season) const
	{
		const ClimateProfile& climate = ClimateOf(regionId);
		WeatherSample out;
		out.snowLineM = SnowLine(climate, season);
		const uint64_t region = HashText(regionId);
		const uint64_t slot = unixMs / m_timing.slotMs;
		const uint64_t inSlot = unixMs % m_timing.slotMs;
		if (Draw(region, slot, 1u) < climate.episodeChance)
		{
			const uint64_t length = m_timing.episodeMinMs + static_cast<uint64_t>(
				static_cast<double>(m_timing.episodeMaxMs - m_timing.episodeMinMs) * Draw(region, slot, 2u));
			const uint64_t start = static_cast<uint64_t>(
				static_cast<double>(m_timing.slotMs - length) * Draw(region, slot, 3u));
			if (inSlot >= start && inSlot < start + length)
			{
				float total = 0.0f;
				for (const float w : climate.weights) total += w;
				float pick = Draw(region, slot, 4u) * total;
				for (size_t k = 1; k < kWeatherKindCount; ++k)
				{
					if (climate.weights[k] <= 0.0f)
						continue;
					out.kind = static_cast<WeatherKind>(k); // dernier poids non nul = repli d'arrondi
					if ((pick -= climate.weights[k]) < 0.0f)
						break;
				}
				out.intensity = 0.45f + 0.55f * Draw(region, slot, 5u);
			}
		}
		FillWind(climate, regionId, unixMs, out);
		return out;
	}

	WeatherSample WeatherSchedule::Forced(std::string_view regionId, uint64_t unixMs, Season season,
		WeatherKind kind, float intensity) const
	{
		const ClimateProfile& climate = ClimateOf(regionId);
		WeatherSample out;
		out.kind = kind;
		out.intensity = kind == WeatherKind::Clear ? 0.0f : std::clamp(intensity, 0.05f, 1.0f);
		out.snowLineM = SnowLine(climate, season);
		FillWind(climate, regionId, unixMs, out);
		return out;
	}

	Season SeasonOfCycle(double worldDays, double daysPerSeason)
	{
		if (!std::isfinite(worldDays) || !(daysPerSeason > 0.0))
			return Season::Neutral;
		const int64_t index = static_cast<int64_t>(std::floor(worldDays / daysPerSeason));
		return static_cast<Season>(1 + static_cast<int>(((index % 4) + 4) % 4));
	}

	const char* WeatherKindLabel(WeatherKind kind)
	{
		switch (kind)
		{
		case WeatherKind::Rain:      return "pluie";
		case WeatherKind::Snow:      return "neige";
		case WeatherKind::Storm:     return "orage";
		case WeatherKind::Sandstorm: return "tempête de sable";
		case WeatherKind::Fog:       return "brouillard";
		default:                     return "temps clair";
		}
	}

	const char* SeasonLabel(Season season)
	{
		switch (season)
		{
		case Season::Spring: return "printemps";
		case Season::Summer: return "été";
		case Season::Autumn: return "automne";
		case Season::Winter: return "hiver";
		default:             return "neutre";
		}
	}

	bool ParseWeatherKind(std::string_view text, WeatherKind& out)
	{
		static const std::pair<const char*, WeatherKind> kNames[] = {
			{ "clair", WeatherKind::Clear }, { "beau", WeatherKind::Clear }, { "clear", WeatherKind::Clear },
			{ "pluie", WeatherKind::Rain }, { "rain", WeatherKind::Rain },
			{ "neige", WeatherKind::Snow }, { "snow", WeatherKind::Snow },
			{ "orage", WeatherKind::Storm }, { "storm", WeatherKind::Storm },
			{ "sable", WeatherKind::Sandstorm }, { "sandstorm", WeatherKind::Sandstorm },
			{ "brouillard", WeatherKind::Fog }, { "fog", WeatherKind::Fog },
		};
		const std::string key = Lower(text);
		for (const auto& [name, kind] : kNames)
			if (key == name)
			{
				out = kind;
				return true;
			}
		return false;
	}

	bool ParseSeason(std::string_view text, Season& out)
	{
		static const std::pair<const char*, Season> kNames[] = {
			{ "neutre", Season::Neutral }, { "neutral", Season::Neutral },
			{ "printemps", Season::Spring }, { "spring", Season::Spring },
			{ "ete", Season::Summer }, { "été", Season::Summer }, { "summer", Season::Summer },
			{ "automne", Season::Autumn }, { "autumn", Season::Autumn },
			{ "hiver", Season::Winter }, { "winter", Season::Winter },
		};
		const std::string key = Lower(text);
		for (const auto& [name, season] : kNames)
			if (key == name)
			{
				out = season;
				return true;
			}
		return false;
	}
}
