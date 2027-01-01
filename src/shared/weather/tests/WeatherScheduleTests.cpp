// METEO.1 — tests du calendrier de la météo (WeatherSchedule), sur le vrai fichier de climats.
// Pas d'assert : le contrôle reste actif en Release.
#include "src/shared/core/Config.h"
#include "src/shared/weather/WeatherSchedule.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

using namespace engine::world::weather;

namespace
{
	int g_failed = 0;
	void Check(bool ok, const char* what)
	{
		if (!ok) ++g_failed;
		std::printf("[%s] %s\n", ok ? "OK" : "FAIL", what);
	}

	constexpr uint64_t kStart = 1798700000000ull; // fin décembre 2026
	constexpr uint64_t kMinute = 60000ull;

	/// Part du temps couvert sur \p days jours réels, pas d'une minute.
	float WetShare(const WeatherSchedule& s, const char* region, int days)
	{
		uint64_t wet = 0, total = 0;
		for (uint64_t t = 0; t < static_cast<uint64_t>(days) * 1440u; ++t, ++total)
			if (s.At(region, kStart + t * kMinute, Season::Neutral).kind != WeatherKind::Clear) ++wet;
		return static_cast<float>(wet) / static_cast<float>(total);
	}
}

int main()
{
	engine::core::Config cfg;
	WeatherSchedule s;
	std::string error;
	Check(s.LoadFromContent(cfg, error), "weather_climates.json du depot lu");
	Check(s.ClimateCount() >= 5u, "climats charges");

	// Toutes les régions du monde ont un climat explicite.
	{
		engine::core::Config master;
		Check(master.LoadFromFile("game/data/world/royaumes/world_master.json"), "world_master.json lu");
		std::ifstream in("game/data/weather/weather_climates.json");
		std::ostringstream text; text << in.rdbuf();
		bool all = true;
		for (int i = 0; master.Has("regions[" + std::to_string(i) + "].id"); ++i)
			all = all && text.str().find("\"id\": \"" + master.GetString("regions[" + std::to_string(i) + "].id", "") + "\"") != std::string::npos;
		Check(all, "chaque region de world_master.json a un climat");
	}

	// Déterministe, et différent d'une région à l'autre.
	{
		bool same = true, differs = false;
		for (uint64_t t = 0; t < 2000; ++t)
		{
			const WeatherSample a = s.At("via_magna", kStart + t * kMinute, Season::Neutral);
			const WeatherSample b = s.At("via_magna", kStart + t * kMinute, Season::Neutral);
			same = same && a.kind == b.kind && a.intensity == b.intensity && a.windYaw == b.windYaw;
			differs = differs || a.kind != s.At("hishtarland", kStart + t * kMinute, Season::Neutral).kind;
		}
		Check(same, "meme region, meme instant : meme meteo");
		Check(differs, "deux regions ont des meteos independantes");
	}

	// Décision 3a : environ 70 % de beau temps, épisodes de 10 à 20 min.
	const float wet = WetShare(s, "via_magna", 60);
	Check(wet > 0.26f && wet < 0.34f, "climat tempere : environ 70 % de beau temps");
	Check(WetShare(s, "desert_central", 60) < 0.20f, "desert : nettement plus sec");
	// Hubert, 01/01/2027 : ni pluie, ni orage, ni neige dans les déserts, hiver compris.
	{
		bool dry = true, sand = false;
		for (const char* region : { "desert_central", "terres_desolees" })
			for (const Season season : { Season::Neutral, Season::Spring, Season::Summer, Season::Autumn, Season::Winter })
				for (uint64_t t = 0; t < 60u * 1440u; t += 5)
				{
					const WeatherKind k = s.At(region, kStart + t * kMinute, season).kind;
					dry = dry && (k == WeatherKind::Clear || k == WeatherKind::Sandstorm);
					sand = sand || k == WeatherKind::Sandstorm;
				}
		Check(dry, "desert : jamais de pluie, d'orage ni de neige, en toute saison");
		Check(sand, "desert : tempetes de sable");
	}
	{
		bool ok = true;
		int episodes = 0;
		uint64_t run = 0;
		bool started = false;
		for (uint64_t t = 0; t < 30u * 1440u * 6u; ++t) // pas de 10 s
		{
			const bool bad = s.At("via_magna", kStart + t * 10000ull, Season::Neutral).kind != WeatherKind::Clear;
			if (bad) ++run;
			else
			{
				// Deux épisodes de créneaux voisins peuvent se toucher : 40 min au plus.
				if (run > 0 && started) { ok = ok && run >= 59u && run <= 241u; ++episodes; }
				started = true;
				run = 0;
			}
		}
		Check(ok && episodes > 500, "episodes de 10 a 20 min");
	}

	// Vent continu d'un créneau à l'autre, intensité et vitesse bornées.
	{
		bool smooth = true, bounded = true;
		WeatherSample prev = s.At("via_magna", kStart, Season::Neutral);
		for (uint64_t t = 1; t < 40000; ++t)
		{
			const WeatherSample w = s.At("via_magna", kStart + t * 5000ull, Season::Neutral);
			const float d = std::fabs(std::remainder(w.windYaw - prev.windYaw, 6.2831853f));
			smooth = smooth && d < 0.02f && (w.kind != prev.kind || std::fabs(w.windSpeed - prev.windSpeed) < 0.1f);
			bounded = bounded && w.intensity >= 0.0f && w.intensity <= 1.0f && w.windSpeed >= 0.0f && w.windSpeed < 30.0f
				&& w.windYaw >= 0.0f && w.windYaw < 6.2832f;
			prev = w;
		}
		Check(smooth, "le vent tourne sans saut");
		Check(bounded, "valeurs bornees");
	}

	// Décision 2 : neige dans les régions froides et en altitude ; partout en hiver.
	Check(s.At("marches_du_nord", kStart, Season::Neutral).snowLineM < 0.0f, "nord : neige a toute altitude");
	Check(s.At("royaume_des_nains_de_lest", kStart, Season::Neutral).snowLineM > 500.0f, "montagne : pluie en vallee, neige en altitude");
	Check(s.At("via_magna", kStart, Season::Neutral).snowLineM > 1000.0f, "plaine : pluie sans saison");
	Check(s.At("via_magna", kStart, Season::Winter).snowLineM <= 0.0f, "plaine : neige en hiver");

	// Météo imposée.
	{
		const WeatherSample f = s.Forced("via_magna", kStart, Season::Neutral, WeatherKind::Storm, 2.0f);
		Check(f.kind == WeatherKind::Storm && f.intensity == 1.0f && f.windSpeed > 10.0f, "orage impose : intensite bornee, vent fort");
		Check(s.Forced("via_magna", kStart, Season::Neutral, WeatherKind::Clear, 1.0f).intensity == 0.0f, "temps clair impose : intensite nulle");
	}

	// Saisons du cycle et lecture des noms.
	Check(SeasonOfCycle(0.0, 28.0) == Season::Spring && SeasonOfCycle(28.0 * 3 + 1, 28.0) == Season::Winter
		&& SeasonOfCycle(28.0 * 4, 28.0) == Season::Spring && SeasonOfCycle(-1.0, 28.0) == Season::Winter
		&& SeasonOfCycle(10.0, 0.0) == Season::Neutral, "cycle des saisons");
	{
		WeatherKind k{}; Season se{};
		Check(ParseWeatherKind("Pluie", k) && k == WeatherKind::Rain && ParseWeatherKind("snow", k) && k == WeatherKind::Snow
			&& !ParseWeatherKind("grenouilles", k), "noms des temps");
		Check(ParseSeason("hiver", se) && se == Season::Winter && !ParseSeason("cycle", se), "noms des saisons");
	}

	// Fichiers invalides : refusés, contenu précédent gardé.
	{
		const size_t before = s.ClimateCount();
		Check(!s.LoadFromText("{", error) && !s.LoadFromText("{\"climates\":[]}", error)
			&& !s.LoadFromText(R"({"default_climate":"a","climates":[{"id":"a"}],"regions":[{"id":"r","climate":"b"}]})", error)
			&& s.ClimateCount() == before, "fichiers invalides refuses");
		WeatherSchedule empty;
		Check(empty.At("x", kStart, Season::Neutral).kind == WeatherKind::Clear, "calendrier vide : temps clair");
	}

	std::printf(g_failed == 0 ? "[ALL OK] WeatherScheduleTests\n" : "[FAILED] %d controle(s)\n", g_failed);
	return g_failed == 0 ? 0 : 1;
}
