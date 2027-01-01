// METEO.1 (31/12/2026) — météo du monde, tenue par le shard.
//
// Le calendrier (WeatherSchedule) donne le temps de chaque région à tout instant ; le shard
// envoie à chaque joueur celui de SA région quand il change (WeatherUpdate, canal fiable).
// Purement visuel et sonore : aucun effet sur le combat ni les déplacements.
// Commandes : /setweather et /setseason (maître de jeu). Doc : docs/meteo/METEO.1_meteo_du_monde.md.

#include "src/shardd/app/ServerAppInternal.h"

#include "src/shardd/app/GmCommandExecutor.h"
#include "src/shardd/world/TickSlicing.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace engine::server
{
	namespace weather = engine::world::weather;

	namespace
	{
		/// Horloge réelle (ms) : même base que l'horloge du monde, commune à tous les shards.
		uint64_t NowUnixMs()
		{
			return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
				std::chrono::system_clock::now().time_since_epoch()).count());
		}

		WeatherUpdateMessage ToMessage(const weather::WeatherSample& s, weather::Season season)
		{
			WeatherUpdateMessage m{};
			m.kind = static_cast<uint8_t>(s.kind);
			m.season = static_cast<uint8_t>(season);
			m.intensityPct = static_cast<uint8_t>(std::lround(std::clamp(s.intensity, 0.0f, 1.0f) * 100.0f));
			m.snowLineM = static_cast<int16_t>(std::clamp(s.snowLineM, -32000.0f, 32000.0f));
			m.windSpeedMps = static_cast<uint8_t>(std::lround(std::clamp(s.windSpeed, 0.0f, 255.0f)));
			// Pas de 1/32 de tour : le vent tourne sans arrêt, un pas plus fin enverrait un
			// message toutes les quelques secondes ; le client lisse la rotation.
			constexpr float kTwoPi = 6.28318530718f;
			m.windYaw256 = static_cast<uint8_t>((std::lround(s.windYaw / kTwoPi * 32.0f) % 32) * 8);
			return m;
		}

		/// Cartes sans météo : pas d'air (Lune), sous terre (Enfers) ou à l'intérieur.
		bool MapHasWeather(engine::world::cells::CellMap map)
		{
			return map == engine::world::cells::CellMap::Royaumes;
		}
	}

	void ServerApp::InitWeather()
	{
		std::string error;
		if (!m_weather.LoadFromContent(m_config, error))
			LOG_WARN(Net, "[Weather] climats indisponibles ({}) : temps clair partout", error);
		weather::WeatherTiming timing;
		const auto minutes = [this](const char* key, double fallback) {
			return static_cast<uint64_t>(std::clamp(m_config.GetDouble(key, fallback), 0.1, 1440.0) * 60000.0);
		};
		timing.slotMs = minutes("game.weather.slot_min", 50.0);
		timing.episodeMinMs = minutes("game.weather.episode_min_min", 10.0);
		timing.episodeMaxMs = minutes("game.weather.episode_max_min", 20.0);
		m_weather.SetTiming(timing);
		const std::string season = m_config.GetString("game.weather.season", "neutral");
		m_weatherSeasonCycle = season == "cycle";
		if (!m_weatherSeasonCycle && !weather::ParseSeason(season, m_weatherSeason))
			LOG_WARN(Net, "[Weather] game.weather.season inconnu : '{}' (neutral utilise)", season);
		m_weatherDaysPerSeason = std::clamp(m_config.GetDouble("game.weather.days_per_season", 28.0), 1.0, 3650.0);
		LOG_INFO(Net, "[Weather] {} climat(s), creneau {} min, episodes {}-{} min, saison {}", m_weather.ClimateCount(),
			timing.slotMs / 60000u, timing.episodeMinMs / 60000u, timing.episodeMaxMs / 60000u,
			m_weatherSeasonCycle ? "cycle" : weather::SeasonLabel(m_weatherSeason));
	}

	weather::Season ServerApp::CurrentSeason(uint64_t unixMs) const
	{
		if (!m_weatherSeasonCycle)
			return m_weatherSeason;
		return weather::SeasonOfCycle(engine::world::GameSeconds(unixMs, m_worldClockParams) / 86400.0, m_weatherDaysPerSeason);
	}

	std::string ServerApp::WeatherRegionAt(float x, float z)
	{
		const gm::GmPlace* region = PlaceDirectory().RegionAt(x, z);
		return region != nullptr ? region->id : std::string();
	}

	weather::WeatherSample ServerApp::WeatherOfRegion(const std::string& regionId, uint64_t unixMs) const
	{
		const weather::Season season = CurrentSeason(unixMs);
		if (const auto it = m_weatherOverrides.find(regionId); it != m_weatherOverrides.end() && unixMs < it->second.untilUnixMs)
			return m_weather.Forced(regionId, unixMs, season, it->second.kind, it->second.intensity);
		return m_weather.At(regionId, unixMs, season);
	}

	void ServerApp::TickWeather()
	{
		// Zone historique : pas de région, le client reste au beau temps.
		if (!m_cellWorld)
			return;
		const uint32_t period = tick_slicing::PeriodTicks(static_cast<uint32_t>(m_tickHz), 0.5);
		const uint64_t nowMs = NowUnixMs();
		for (ConnectedClient& client : m_clients)
		{
			// Première météo : dès le premier tick en jeu ; ensuite toutes les 2 s, étalé.
			if (client.weatherSent && !tick_slicing::IsSliceTurn(client.clientId, m_currentTick, period))
				continue;
			if (!std::isfinite(client.positionMetersX) || !std::isfinite(client.positionMetersZ))
				continue;
			const engine::world::cells::CellMap map = ClientCellMap(client);
			const weather::WeatherSample sample = MapHasWeather(map)
				? WeatherOfRegion(WeatherRegionAt(client.positionMetersX, client.positionMetersZ), nowMs)
				: weather::WeatherSample{};
			WeatherUpdateMessage message = ToMessage(sample, CurrentSeason(nowMs));
			const bool immediate = !client.weatherSent || client.weatherMap != map;
			if (!immediate && message == client.weatherLast)
				continue;
			client.weatherLast = message; // mémorisé sans « immediate » : comparé tel quel
			client.weatherSent = true;
			client.weatherMap = map;
			message.immediate = immediate;
			(void)SendDatagram(client.endpoint, EncodeWeatherUpdate(message));
		}
	}

	// ---- Commandes MJ -----------------------------------------------------------

	void GmCommandExecutor::CmdSetWeather()
	{
		if (!RequireActor())
			return;
		if (!app.m_cellWorld || !MapHasWeather(ServerApp::ClientCellMap(*actor)))
			return Fail(GmCommandStatus::Unavailable, "Pas de météo sur cette carte (seulement sur le continent).");
		const uint64_t nowMs = NowUnixMs();
		const gm::GmPlace* place = Places().RegionAt(actor->positionMetersX, actor->positionMetersZ);
		const std::string region = place != nullptr ? place->id : std::string();
		const std::string regionName = place != nullptr ? place->name : std::string("hors région (mer)");
		if (args.empty())
		{
			const weather::WeatherSample s = app.WeatherOfRegion(region, nowMs);
			const auto forced = app.m_weatherOverrides.find(region);
			const bool isForced = forced != app.m_weatherOverrides.end() && nowMs < forced->second.untilUnixMs;
			return Say(regionName + " : " + weather::WeatherKindLabel(s.kind) + " (intensité "
				+ engine::admin::FormatFixed(s.intensity * 100.0f, 0) + " %)" + (isForced ? ", imposée" : "") + ", vent "
				+ engine::admin::FormatFixed(s.windSpeed, 0) + " m/s, neige au-dessus de " + engine::admin::FormatFixed(s.snowLineM, 0)
				+ " m, climat " + app.m_weather.ClimateOf(region).label + ", saison "
				+ weather::SeasonLabel(app.CurrentSeason(nowMs)) + (app.m_weatherSeasonCycle ? " (cycle)" : "") + ".");
		}
		const std::string sub = engine::admin::ToLowerAscii(args[0]);
		if (sub == "auto")
		{
			app.m_weatherOverrides.erase(region);
			return Say(regionName + " : météo normale rétablie.");
		}
		weather::WeatherKind kind{};
		if (!weather::ParseWeatherKind(sub, kind))
			return Usage("/setweather [clair|pluie|orage|neige|brouillard|sable|auto] [intensité 5-100] [minutes 1-240]");
		int64_t intensity = 80;
		int64_t minutes = 30;
		if (args.size() >= 2u)
		{
			const auto v = engine::admin::ParseInt(args[1]);
			if (!v || *v < 5 || *v > 100)
				return Usage("/setweather <temps> [intensité 5-100] [minutes 1-240]");
			intensity = *v;
		}
		if (args.size() >= 3u)
		{
			const auto v = engine::admin::ParseInt(args[2]);
			if (!v || *v < 1 || *v > 240)
				return Usage("/setweather <temps> [intensité 5-100] [minutes 1-240]");
			minutes = *v;
		}
		ServerApp::WeatherOverride o;
		o.kind = kind;
		o.intensity = static_cast<float>(intensity) / 100.0f;
		o.untilUnixMs = nowMs + static_cast<uint64_t>(minutes) * 60000ull;
		app.m_weatherOverrides[region] = o;
		Say(regionName + " : " + weather::WeatherKindLabel(kind) + " pendant " + std::to_string(minutes)
			+ " min (fondu d'environ 30 s) — /setweather auto pour revenir à la normale."
			+ (kind == weather::WeatherKind::Rain || kind == weather::WeatherKind::Snow || kind == weather::WeatherKind::Storm
				? " Rien ne tombe sur le désert." : ""));
	}

	void GmCommandExecutor::CmdSetSeason()
	{
		const uint64_t nowMs = NowUnixMs();
		if (args.empty())
			return Say(std::string("Saison : ") + weather::SeasonLabel(app.CurrentSeason(nowMs))
				+ (app.m_weatherSeasonCycle ? " (cycle)." : "."));
		const std::string sub = engine::admin::ToLowerAscii(args[0]);
		weather::Season season{};
		if (sub == "cycle")
			app.m_weatherSeasonCycle = true;
		else if (weather::ParseSeason(sub, season))
		{
			app.m_weatherSeasonCycle = false;
			app.m_weatherSeason = season;
		}
		else
			return Usage("/setseason [neutre|printemps|ete|automne|hiver|cycle]");
		Say(std::string("Saison du shard : ") + weather::SeasonLabel(app.CurrentSeason(nowMs))
			+ (app.m_weatherSeasonCycle ? " (cycle)" : "") + ", jusqu'au redémarrage.");
	}
}
