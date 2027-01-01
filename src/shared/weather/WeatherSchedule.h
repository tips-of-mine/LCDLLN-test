#pragma once

// METEO.1 (31/12/2026) — calendrier de la météo du monde, par région.
//
// La météo est une FONCTION PURE de (région, heure réelle, saison) : rien n'est tiré au
// hasard à l'exécution ni gardé en base. Deux shards, ou un shard redémarré, donnent donc la
// même météo au même instant, et deux joueurs d'une même région voient le même temps.
//
// Découpage : le temps réel est coupé en créneaux (50 min par défaut). Chaque créneau d'une
// région contient au plus UN épisode de mauvais temps, de 10 à 20 min, placé au hasard dans
// le créneau. Un climat tempéré a toujours son épisode : 15 min en moyenne sur 50, soit
// environ 70 % de beau temps. Les climats secs en ont moins (`episode_chance`).
//
// Pluie ou neige : chaque climat a une « limite de neige » (m) par saison. Une pluie devient
// neige au-dessus de cette altitude (le client fait le fondu). Un climat froid a une limite
// sous le niveau de la mer : il n'y pleut jamais, il y neige.
//
// Saisons : `neutral` par défaut (le jeu n'a pas encore de cycle des saisons). `cycle` les
// fait tourner ; en hiver, la limite de neige descend à 0 dans presque tous les climats :
// il neige alors partout. Réglage : game.weather.season ; en jeu : /setseason.
//
// Données : game/data/weather/weather_climates.json (lu par le shard seul).
// Tests : tests/WeatherScheduleTests.cpp.

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>

namespace engine::core { class Config; }

namespace engine::world::weather
{
	/// Temps qu'il fait. Valeurs transmises au client (WeatherUpdateMessage::kind) :
	/// identiques au WeatherKind historique (WeatherPayloads.h), ne pas renuméroter.
	enum class WeatherKind : uint8_t
	{
		Clear     = 0,
		Rain      = 1,
		Snow      = 2,
		Storm     = 3,
		Sandstorm = 4,
		Fog       = 5,
		Count
	};

	/// Saison du monde. Neutral : aucune saison (« même saison partout »).
	enum class Season : uint8_t
	{
		Neutral = 0,
		Spring  = 1,
		Summer  = 2,
		Autumn  = 3,
		Winter  = 4,
		Count
	};

	inline constexpr size_t kWeatherKindCount = static_cast<size_t>(WeatherKind::Count);
	inline constexpr size_t kSeasonCount = static_cast<size_t>(Season::Count);

	/// Climat d'une ou plusieurs régions.
	struct ClimateProfile
	{
		std::string id;
		std::string label; ///< nom affiché (`/setweather`), identifiant par défaut
		float episodeChance = 1.0f; ///< probabilité [0, 1] qu'un créneau contienne un épisode
		/// Poids relatifs de chaque temps pendant un épisode (Clear ignoré).
		std::array<float, kWeatherKindCount> weights{};
		/// Limite pluie / neige (m) par saison.
		std::array<float, kSeasonCount> snowLineM{ 1900.0f, 1900.0f, 2600.0f, 1600.0f, 0.0f };
		float windMin = 2.0f; ///< vent par beau temps, borne basse (m/s)
		float windMax = 6.0f; ///< vent par beau temps, borne haute (m/s)
	};

	/// Durées du calendrier (ms réelles).
	struct WeatherTiming
	{
		uint64_t slotMs       = 50ull * 60ull * 1000ull;
		uint64_t episodeMinMs = 10ull * 60ull * 1000ull;
		uint64_t episodeMaxMs = 20ull * 60ull * 1000ull;
	};

	/// Météo d'une région à un instant.
	struct WeatherSample
	{
		WeatherKind kind = WeatherKind::Clear;
		float intensity  = 0.0f;   ///< [0, 1] ; 0 par beau temps
		float snowLineM  = 100000.0f; ///< altitude (m) au-dessus de laquelle la pluie est de la neige
		float windSpeed  = 0.0f;   ///< m/s
		float windYaw    = 0.0f;   ///< direction VERS laquelle souffle le vent (rad, 0 = +X, π/2 = +Z)
	};

	class WeatherSchedule final
	{
	public:
		/// Lit les climats et l'affectation des régions depuis \p json (format de
		/// weather_climates.json). \return false (contenu inchangé) si le JSON est invalide,
		/// sans climat, ou si une région ou le défaut désigne un climat inconnu ; la cause
		/// est dans \p outError.
		bool LoadFromText(std::string_view json, std::string& outError);

		/// Charge `weather/weather_climates.json` sous paths.content. Effet de bord : lecture disque.
		bool LoadFromContent(const engine::core::Config& config, std::string& outError);

		/// Durées du calendrier. Valeurs incohérentes ramenées à des bornes sûres
		/// (créneau ≥ 1 min, épisode ≤ créneau, minimum ≤ maximum).
		void SetTiming(const WeatherTiming& timing);
		const WeatherTiming& Timing() const { return m_timing; }

		/// Climat de \p regionId, ou climat par défaut (mer, région non citée).
		const ClimateProfile& ClimateOf(std::string_view regionId) const;

		/// Météo de \p regionId à \p unixMs (horloge réelle, ms). Fonction pure.
		WeatherSample At(std::string_view regionId, uint64_t unixMs, Season season) const;

		/// Météo imposée (/setweather) : même vent et même limite de neige que le calendrier,
		/// temps et intensité donnés. La neige imposée tombe à toute altitude.
		WeatherSample Forced(std::string_view regionId, uint64_t unixMs, Season season,
			WeatherKind kind, float intensity) const;

		bool Loaded() const { return !m_climates.empty(); }
		size_t ClimateCount() const { return m_climates.size(); }

	private:
		float SnowLine(const ClimateProfile& climate, Season season) const;
		/// Vent de fond, puis renforcé par le temps qu'il fait.
		void FillWind(const ClimateProfile& climate, std::string_view regionId, uint64_t unixMs, WeatherSample& out) const;

		std::unordered_map<std::string, ClimateProfile> m_climates;
		std::unordered_map<std::string, std::string> m_regionClimate;
		std::string m_defaultClimate;
		WeatherTiming m_timing{};
	};

	/// Saison du cycle à \p worldDays (jours de jeu écoulés) : quatre saisons de
	/// \p daysPerSeason jours, à partir du printemps.
	Season SeasonOfCycle(double worldDays, double daysPerSeason);

	/// « pluie », « neige »… (affichage en français).
	const char* WeatherKindLabel(WeatherKind kind);
	/// « printemps », « hiver »… (affichage en français).
	const char* SeasonLabel(Season season);

	/// Lit un temps en français ou en anglais, sans casse (« pluie », « rain », « clair »…).
	/// \return false si inconnu.
	bool ParseWeatherKind(std::string_view text, WeatherKind& out);
	/// Lit une saison (« hiver », « winter », « neutre »…). « cycle » n'est pas une saison.
	bool ParseSeason(std::string_view text, Season& out);
}
