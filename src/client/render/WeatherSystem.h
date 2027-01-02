#pragma once

// Météo côté client (M38.2, refaite par METEO.1 le 31/12/2026).
//
// Le shard décide du temps (WeatherUpdate) ; ce module en tire les quantités utilisées par le
// rendu et le son, avec un fondu d'environ 30 s : pluie, neige, sable, brouillard, orage, vent,
// sol mouillé, éclairs. Aucune particule ici : la pluie et la neige sont calculées par le GPU
// (WeatherFxPass, weather_fx.vert).
//
// Module sans dépendance graphique : testé par tests/WeatherSystemTests.cpp.

#include <cstdint>

namespace engine::render
{
	/// Temps affiché. Ordre propre au client : voir WeatherKindMap.h pour la conversion.
	enum class WeatherState : uint8_t
	{
		Clear     = 0,
		Rain      = 1,
		Snow      = 2,
		Fog       = 3,
		Storm     = 4,
		Sandstorm = 5,
	};

	/// METEO.3 (02/01/2027) — trois brouillards différents, choisis selon l'heure et l'intensité
	/// annoncée par le shard (donc les mêmes pour tous les joueurs d'une région).
	enum class FogType : uint8_t
	{
		Morning, ///< brume au ras du sol, ciel dégagé au-dessus (de 5 h à 9 h)
		Banks,   ///< nappes qui dérivent, séparées par de l'air clair
		Thick,   ///< brouillard épais, portée de vue courte
	};
	/// Intensité à partir de laquelle un brouillard de journée est épais.
	inline constexpr float kThickFogStrength = 0.72f;
	FogType FogTypeFor(float hour, float strength);

	/// Brume d'un matin de beau temps [0, 1] : environ un matin sur deux, de 5 h à 8 h 30.
	/// \param gameDay jour de jeu (DayNightCycle::State::gameDay).
	float ClearMorningMist(float hour, int64_t gameDay);

	/// Brume sur les lacs de forêt [0, 1] : vers l'aube, quelques minutes réelles, au printemps, en
	/// automne et tant que le jeu n'a pas de saisons. \param season engine::world::weather::Season.
	/// \param calm [0, 1] : 0 sous la pluie, la neige ou un vent fort.
	float LakeMistShare(float hour, uint8_t season, float calm);

	struct WeatherConfig
	{
		/// Durée (s) d'un changement de temps complet.
		float transitionDuration = 30.0f;
		/// Durée (s) pour qu'un sol sec soit détrempé, puis pour qu'il sèche.
		float wetSeconds = 45.0f;
		float drySeconds = 180.0f;
		/// Durée (s) pour que le manteau de neige soit complet, puis pour qu'il fonde (METEO.2).
		float snowCoverSeconds = 100.0f;
		float snowMeltSeconds = 240.0f;
		/// Demi-hauteur (m) de la bande où la pluie devient neige, autour de la limite de neige.
		float snowBandM = 60.0f;
		/// Éclairs pendant l'orage (désactivable : lumière brève à l'écran).
		bool lightning = true;
	};

	class WeatherSystem final
	{
	public:
		void Init(const WeatherConfig& config = {});

		/// Change le temps. \param strength intensité de l'épisode [0, 1].
		/// \param immediate vrai : sans fondu (entrée en jeu, changement de carte).
		void SetWeather(WeatherState target, float strength = 1.0f, bool immediate = false);

		/// Vent annoncé par le shard : vitesse (m/s) et direction vers laquelle il souffle
		/// (rad, 0 = +X, π/2 = +Z). Suivi en douceur, sauf \p immediate.
		void SetWind(float speedMps, float yawRad, bool immediate = false);

		/// Altitude (m) au-dessus de laquelle la pluie est de la neige.
		void SetSnowLine(float altitudeM) { m_snowLineM = altitudeM; }

		/// Heure du monde et brume de beau temps visée (METEO.3). À appeler avant Tick.
		void SetFogContext(float hour, float clearMist) { m_hour = hour; m_clearMist = clearMist; }

		/// Avance les fondus, le séchage du sol et les éclairs.
		void Tick(float deltaSeconds);

		// ---- Transition (nuages, ciel) : interpoler current -> target par intensity ----
		WeatherState GetCurrentState() const { return m_current; }
		WeatherState GetTargetState() const { return m_target; }
		float GetIntensity() const { return m_intensity; }

		// ---- Quantités fondues [0, 1] ----
		/// Pluie à l'altitude \p altitudeM (nulle au-dessus de la limite de neige).
		float RainAmount(float altitudeM) const { return m_precipitation * (1.0f - SnowShare(altitudeM)); }
		/// Neige à l'altitude \p altitudeM.
		float SnowAmount(float altitudeM) const { return m_precipitation * SnowShare(altitudeM); }
		/// Part de neige [0, 1] dans les précipitations à \p altitudeM.
		float SnowShare(float altitudeM) const;
		float SandAmount() const { return m_sand; }
		/// Brouillard général : portée de vue, ciel caché.
		float FogAmount() const { return m_fog; }
		/// Brume au ras du sol, puis nappes qui dérivent (METEO.3).
		float MistAmount() const { return m_mist; }
		float FogBankAmount() const { return m_banks; }
		float StormAmount() const { return m_storm; }
		/// Sol mouillé : monte plus lentement que la pluie, sèche encore plus lentement.
		float Wetness() const { return m_wetness; }

		// ---- Neige au sol (METEO.2) ----
		/// Manteau [0, 1] laissé par un temps de neige, à toute altitude.
		float SnowCoverAll() const { return m_coverAll; }
		/// Manteau [0, 1] laissé par les précipitations au-dessus de la limite de neige : à
		/// multiplier par la part de neige de l'altitude (lighting.frag le fait par pixel).
		float SnowCoverHigh() const { return m_coverHigh; }
		/// Manteau [0, 1] à l'altitude \p altitudeM.
		float SnowCoverAt(float altitudeM) const;
		float SnowLine() const { return m_snowLineM; }
		float SnowBand() const { return m_cfg.snowBandM; }
		/// Fonte accélérée (entrée dans un désert) : multiplie la vitesse de fonte.
		void SetMeltRate(float rate) { m_meltRate = rate > 0.0f ? rate : 1.0f; }

		// ---- Vent ----
		float WindSpeed() const { return m_windSpeed; }
		float WindDirX() const;
		float WindDirZ() const;

		// ---- Éclairs ----
		/// Lumière de l'éclair en cours [0, 1], 0 le reste du temps. Un seul éclat doux par
		/// éclair (montée 60 ms, descente 400 ms), au plus un toutes les 12 s : pas de
		/// clignotement rapide.
		float LightningFlash() const { return m_flash; }
		/// Vrai une seule fois quand le tonnerre du dernier éclair doit se faire entendre.
		bool ConsumeThunder();

	private:
		float NextRandom();
		/// Part de neige due à la seule altitude (limite de neige et sa bande).
		float SnowShareByAltitude(float altitudeM) const;

		WeatherConfig m_cfg{};
		WeatherState m_current = WeatherState::Clear;
		WeatherState m_target  = WeatherState::Clear;
		float m_intensity = 1.0f;     ///< avancement current -> target
		float m_strength  = 1.0f;     ///< intensité de l'épisode visé
		float m_snowLineM = 100000.0f;

		float m_precipitation = 0.0f; ///< pluie + neige
		float m_forcedSnow    = 0.0f; ///< temps « neige » : neige à toute altitude
		float m_sand = 0.0f, m_fog = 0.0f, m_storm = 0.0f, m_wetness = 0.0f;
		float m_mist = 0.0f, m_banks = 0.0f; ///< brume au sol et nappes (METEO.3)
		float m_hour = 12.0f, m_clearMist = 0.0f;
		float m_coverAll = 0.0f, m_coverHigh = 0.0f; ///< neige au sol (SnowCoverAll, SnowCoverHigh)
		float m_meltRate = 1.0f;

		float m_windSpeed = 2.0f, m_windSpeedTarget = 2.0f;
		float m_windYaw = 0.0f, m_windYawTarget = 0.0f;

		float m_nextStrikeS = 12.0f;  ///< avant le prochain éclair
		float m_strikeAgeS  = 10.0f;  ///< âge de l'éclair en cours
		float m_thunderInS  = -1.0f;  ///< avant le tonnerre (< 0 : aucun)
		bool  m_thunderReady = false;
		float m_flash = 0.0f;
		uint32_t m_rng = 0x9E3779B9u;
	};
}
