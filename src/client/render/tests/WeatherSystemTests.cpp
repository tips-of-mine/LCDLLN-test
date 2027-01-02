// METEO.1 — tests des fondus de la météo client. Pas d'assert : actif aussi en Release.
#include "src/client/render/WeatherSystem.h"

#include <cmath>
#include <cstdio>

using engine::render::WeatherConfig;
using engine::render::WeatherState;
using engine::render::WeatherSystem;

namespace
{
	int g_failed = 0;
	void Check(bool ok, const char* what)
	{
		if (!ok) ++g_failed;
		std::printf("[%s] %s\n", ok ? "OK" : "FAIL", what);
	}
	void Run(WeatherSystem& w, float seconds)
	{
		for (float t = 0.0f; t < seconds; t += 1.0f / 60.0f) w.Tick(1.0f / 60.0f);
	}
}

int main()
{
	WeatherSystem w;
	w.Init(WeatherConfig{});
	Run(w, 5.0f);
	Check(w.RainAmount(50.0f) == 0.0f && w.Wetness() == 0.0f && w.LightningFlash() == 0.0f, "beau temps : rien");

	// Pluie : monte en fondu, le sol se mouille après, et la pluie s'arrête aussi en fondu.
	w.SetSnowLine(1900.0f);
	w.SetWeather(WeatherState::Rain, 1.0f);
	Run(w, 5.0f);
	const float early = w.RainAmount(50.0f);
	Check(early > 0.05f && early < 0.4f, "la pluie arrive progressivement");
	Run(w, 60.0f);
	const float full = w.RainAmount(50.0f);
	Check(full > 0.7f && w.Wetness() > 0.9f, "pluie etablie, sol mouille");
	Check(w.SnowAmount(50.0f) == 0.0f && w.SnowAmount(2500.0f) > 0.7f && w.RainAmount(2500.0f) == 0.0f, "neige au-dessus de la limite");
	w.SetWeather(WeatherState::Clear);
	Run(w, 5.0f);
	Check(w.RainAmount(50.0f) > 0.3f, "la pluie ne s'arrete pas net");
	Run(w, 40.0f);
	Check(w.RainAmount(50.0f) == 0.0f && w.Wetness() > 0.5f, "pluie finie, sol encore mouille");
	Run(w, 200.0f);
	Check(w.Wetness() == 0.0f, "le sol seche");

	// Neige imposée en plaine : pas de pluie au début ni à la fin.
	w.SetWeather(WeatherState::Snow, 1.0f);
	bool noRain = true;
	for (int i = 0; i < 40 * 60; ++i) { w.Tick(1.0f / 60.0f); noRain = noRain && w.RainAmount(50.0f) == 0.0f; }
	Check(noRain && w.SnowAmount(50.0f) > 0.9f, "temps de neige : neige en plaine, jamais de pluie");
	w.SetWeather(WeatherState::Clear);
	for (int i = 0; i < 40 * 60; ++i) { w.Tick(1.0f / 60.0f); noRain = noRain && w.RainAmount(50.0f) == 0.0f; }
	Check(noRain && w.SnowAmount(50.0f) == 0.0f, "la neige finit sans pluie");

	// Entrée en jeu : météo établie tout de suite.
	w.SetWeather(WeatherState::Storm, 1.0f, true);
	Check(w.RainAmount(0.0f) > 0.9f && w.StormAmount() > 0.99f && w.GetIntensity() == 1.0f, "immediat : orage etabli");

	// Éclairs : espacés d'au moins 12 s, tonnerre après chaque éclair.
	{
		int strikes = 0, thunders = 0;
		float last = -100.0f, gap = 1e9f, prev = 0.0f;
		for (int i = 0; i < 600 * 60; ++i)
		{
			w.Tick(1.0f / 60.0f);
			if (prev == 0.0f && w.LightningFlash() > 0.0f)
			{
				const float t = static_cast<float>(i) / 60.0f;
				gap = std::fmin(gap, t - last);
				last = t;
				++strikes;
			}
			prev = w.LightningFlash();
			if (w.ConsumeThunder()) ++thunders;
		}
		Check(strikes >= 12 && strikes <= 50 && gap >= 11.9f, "eclairs espaces d'au moins 12 s");
		Check(std::abs(strikes - thunders) <= 1, "un coup de tonnerre par eclair");
	}

	// Vent : plus court chemin entre 350° et 10°.
	w.SetWind(5.0f, 6.1f, true);
	w.SetWind(12.0f, 0.17f);
	bool shortWay = true;
	for (int i = 0; i < 1800; ++i) { w.Tick(1.0f / 60.0f); shortWay = shortWay && w.WindDirX() > 0.9f; }
	Check(shortWay && std::fabs(w.WindSpeed() - 12.0f) < 0.2f, "le vent tourne par le plus court chemin");

	// METEO.2 — neige au sol : plaques puis manteau complet, fonte lente, plus rapide sous la pluie.
	{
		WeatherSystem s;
		s.Init(WeatherConfig{});
		s.SetSnowLine(1900.0f);
		s.SetWeather(WeatherState::Snow, 1.0f);
		Run(s, 45.0f);
		const float patches = s.SnowCoverAt(50.0f);
		Check(patches > 0.15f && patches < 0.6f, "neige au sol : d'abord des plaques");
		Run(s, 90.0f);
		Check(s.SnowCoverAt(50.0f) >= 0.99f, "puis tout le decor est blanc");
		s.SetWeather(WeatherState::Clear);
		Run(s, 90.0f);
		const float melting = s.SnowCoverAt(50.0f);
		Check(melting > 0.5f && melting < 0.9f, "la neige fond lentement");
		WeatherSystem rain = s, desert = s;
		rain.SetWeather(WeatherState::Rain, 1.0f);
		desert.SetMeltRate(6.0f);
		Run(s, 40.0f); Run(rain, 40.0f); Run(desert, 40.0f);
		Check(rain.SnowCoverAt(50.0f) < s.SnowCoverAt(50.0f) - 0.1f, "la pluie fait fondre plus vite");
		Check(desert.SnowCoverAt(50.0f) == 0.0f, "fonte acceleree sur le desert");
		Run(s, 200.0f);
		Check(s.SnowCoverAt(50.0f) == 0.0f, "puis il n'en reste rien");
		// Pluie en plaine, neige en montagne : le manteau suit l'altitude.
		s.SetWeather(WeatherState::Rain, 1.0f, true);
		Check(s.SnowCoverAt(50.0f) == 0.0f && s.SnowCoverAt(2500.0f) > 0.95f, "manteau seulement au-dessus de la limite de neige");
		s.SetWeather(WeatherState::Snow, 1.0f, true);
		Check(s.SnowCoverAt(50.0f) > 0.95f, "entree en jeu sous la neige : deja blanc");
	}

	// METEO.3 — trois brouillards selon l'heure et l'intensité.
	{
		using engine::render::ClearMorningMist;
		using engine::render::LakeMistShare;
		const auto fogAt = [](float hour, float strength) {
			WeatherSystem f;
			f.Init(WeatherConfig{});
			f.SetFogContext(hour, 0.0f);
			f.SetWeather(WeatherState::Fog, strength, true);
			return f;
		};
		const WeatherSystem morning = fogAt(6.5f, 1.0f), banks = fogAt(14.0f, 0.5f), thick = fogAt(14.0f, 0.9f);
		Check(morning.MistAmount() > 0.9f && morning.FogAmount() < 0.15f && morning.FogBankAmount() == 0.0f, "matin : brume au ras du sol, ciel degage");
		Check(banks.FogBankAmount() > 0.7f && banks.FogAmount() < 0.3f, "journee, intensite faible : nappes");
		Check(thick.FogAmount() > 0.85f && thick.MistAmount() == 0.0f, "journee, intensite forte : brouillard epais");
		int misty = 0;
		bool window = true;
		for (int64_t day = 0; day < 400; ++day)
		{
			misty += ClearMorningMist(6.5f, day) > 0.5f ? 1 : 0;
			window = window && ClearMorningMist(12.0f, day) == 0.0f && ClearMorningMist(4.0f, day) == 0.0f;
		}
		Check(misty > 140 && misty < 260 && window, "brume de beau temps : un matin sur deux environ, jamais a midi");
		Check(LakeMistShare(6.5f, 1u, 1.0f) == 1.0f && LakeMistShare(6.5f, 3u, 1.0f) == 1.0f && LakeMistShare(6.5f, 0u, 1.0f) == 1.0f,
			"lacs : printemps, automne, et sans saisons");
		Check(LakeMistShare(6.5f, 2u, 1.0f) == 0.0f && LakeMistShare(6.5f, 4u, 1.0f) == 0.0f
			&& LakeMistShare(12.0f, 1u, 1.0f) == 0.0f && LakeMistShare(6.5f, 1u, 0.0f) == 0.0f, "lacs : ni ete, ni hiver, ni midi, ni sous la pluie");
	}

	// Changement en plein fondu, puis durées extrêmes : valeurs bornées.
	w.SetWeather(WeatherState::Fog); Run(w, 3.0f);
	w.SetWeather(WeatherState::Sandstorm); w.Tick(1.0e6f); w.Tick(0.0f); w.Tick(-1.0f);
	Check(w.SandAmount() > 0.9f && w.FogAmount() == 0.0f && w.RainAmount(0.0f) == 0.0f, "tempete de sable sans pluie");

	std::printf(g_failed == 0 ? "[ALL OK] WeatherSystemTests\n" : "[FAILED] %d\n", g_failed);
	return g_failed == 0 ? 0 : 1;
}
