#include "src/client/render/DayNightCycle.h"

#include "src/shared/core/Log.h"

#include <chrono>
#include <cmath>

namespace engine::render
{
	// -------------------------------------------------------------------------
	// Constants
	// -------------------------------------------------------------------------

	namespace
	{
		constexpr float kPi    = 3.14159265358979323846f;
		constexpr float kTwoPi = 6.28318530717958647692f;

		// ---- Sky colour keyframes  (time in hours) --------------------------

		/// Night sky (0 h = midnight).
		constexpr float kSkyZenithNight[3]  = { 0.004f, 0.005f, 0.012f };
		constexpr float kSkyHorizonNight[3] = { 0.012f, 0.014f, 0.025f };

		/// Dawn / dusk sky (≈ 6 h / 18 h).
		constexpr float kSkyZenithDawn[3]  = { 0.30f, 0.18f, 0.45f };
		constexpr float kSkyHorizonDawn[3] = { 0.90f, 0.50f, 0.20f };

		/// Noon sky (12 h).
		constexpr float kSkyZenithNoon[3]  = { 0.08f, 0.22f, 0.68f };
		constexpr float kSkyHorizonNoon[3] = { 0.55f, 0.76f, 0.96f };

		// ---- Light colour keyframes ------------------------------------------

		/// Noon sunlight colour (white-ish).
		constexpr float kLightColorNoon[3]    = { 1.00f, 0.98f, 0.90f };
		/// Sunrise / sunset colour (warm orange).
		constexpr float kLightColorSunrise[3] = { 1.00f, 0.55f, 0.20f };
		/// Moonlight colour (cold, dim).
		constexpr float kLightColorMoon[3]    = { 0.20f, 0.25f, 0.45f };

		/// Intensity multipliers for the directional light.
		constexpr float kIntensityDay   = 1.00f;
		constexpr float kIntensityNight = 0.10f; ///< Moonlight (spec: 0.1).

		/// Minimum ambient to avoid pitch-black nights (spec: "avoid pitch black night").
		constexpr float kAmbientNightMin = 0.02f;

		// ---- Azimuth: fixed east->west sun path (simplified) ----------------
		/// Azimuth angle at dawn (radians) — sun rises in the east.
		constexpr float kAzimuthDawn  = kPi * 0.75f; // 135°
		/// Azimuth angle at dusk (radians) — sun sets in the west.
		constexpr float kAzimuthDusk  = kPi * 0.25f; // 45°
	}

	// -------------------------------------------------------------------------
	// Helpers
	// -------------------------------------------------------------------------

	/*static*/ void DayNightCycle::LerpColor3(const float a[3], const float b[3], float t, float out[3])
	{
		out[0] = a[0] + (b[0] - a[0]) * t;
		out[1] = a[1] + (b[1] - a[1]) * t;
		out[2] = a[2] + (b[2] - a[2]) * t;
	}

	/*static*/ float DayNightCycle::Clamp(float v, float lo, float hi)
	{
		if (v < lo) return lo;
		if (v > hi) return hi;
		return v;
	}

	/*static*/ void DayNightCycle::DirFromElevAzimuth(float sinElev, float azimuth, float out[3])
	{
		const float s    = Clamp(sinElev, -1.0f, 1.0f);
		const float elev = std::asin(s);     // angle réel d'élévation
		const float ce   = std::cos(elev);   // composante horizontale
		out[0] = ce * std::cos(azimuth);
		out[1] = s;                          // sin(elev) == s
		out[2] = ce * std::sin(azimuth);
	}

	/// Horodatage Unix courant (ms) cote client. Utilise system_clock (horloge
	/// murale) pour pouvoir le comparer a serverTimeUnixMs (lui aussi murale).
	/*static*/ uint64_t DayNightCycle::NowMsClient()
	{
		return static_cast<uint64_t>(
			std::chrono::duration_cast<std::chrono::milliseconds>(
				std::chrono::system_clock::now().time_since_epoch()).count());
	}

	// -------------------------------------------------------------------------
	// DayNightCycle::SetServerClock — bascule en mode driven (Task 6.1)
	// -------------------------------------------------------------------------

	/// Stocke les params serveur + calcule l'offset d'horloge et active le mode
	/// driven. Effet de bord : m_driven=true (le fallback local est neutralise).
	void DayNightCycle::SetServerClock(const engine::world::WorldClockParams& p,
	                                   uint64_t serverTimeUnixMs, uint64_t clientRecvUnixMs)
	{
		m_serverParams  = p;
		m_clockOffsetMs = static_cast<int64_t>(serverTimeUnixMs)
		                - static_cast<int64_t>(clientRecvUnixMs);
		m_driven        = true;
	}

	// -------------------------------------------------------------------------
	// DayNightCycle::Init
	// -------------------------------------------------------------------------

	void DayNightCycle::Init(const Params& params)
	{
		m_timeOfDay = params.initialTimeOfDay;
		m_timeScale = (params.timeScale > 0.0f) ? params.timeScale : 60.0f;

		// Wrap initial time into [0, 24).
		while (m_timeOfDay >= 24.0f) m_timeOfDay -= 24.0f;
		while (m_timeOfDay <   0.0f) m_timeOfDay += 24.0f;

		ComputeState();

		LOG_INFO(Render, "[DayNightCycle] Init OK (time={:.2f}h timeScale={:.1f}x)",
		         m_timeOfDay, m_timeScale);
	}

	// -------------------------------------------------------------------------
	// DayNightCycle::Advance
	// -------------------------------------------------------------------------

	void DayNightCycle::Advance(float deltaSeconds)
	{
		// --- Mode driven (Task 6.1) : horloge serveur autoritaire ------------
		// Quand SetServerClock a ete appele, on RECALCULE timeOfDay + phase
		// lunaire chaque frame depuis l'horloge serveur synchronisee. Le calcul
		// partant toujours de l'instant present corrige de l'offset, il est
		// exact et fluide, SANS derive accumulee (la re-sync periodique cote
		// Engine rafraichit m_clockOffsetMs pour corriger le drift d'horloge).
		if (m_driven)
		{
			const uint64_t nowServerMs = static_cast<uint64_t>(
				static_cast<int64_t>(NowMsClient()) + m_clockOffsetMs);
			const double gameSec = engine::world::GameSeconds(nowServerMs, m_serverParams);
			m_timeOfDay          = engine::world::TimeOfDayHours(gameSec);
			m_state.gameDay      = static_cast<int64_t>(std::floor(gameSec / 86400.0));
			m_state.moonPhase    = engine::world::LunarPhase(gameSec, m_serverParams.lunarPeriodGameSec);
			// Illumination : meme courbe cosinus que le calendrier lunaire
			// (max a la phase 7 = pleine lune, min aux phases 0/15 = nouvelle).
			const float t = (static_cast<float>(m_state.moonPhase) - 7.0f) * (3.14159265f / 8.0f);
			m_state.moonIllumination = 0.5f * (1.0f + std::cos(t));
			ComputeState();
			return;
		}

		// --- Fallback LOCAL (mode solo / serveur muet) : inchange ------------
		// Advance in-game time: each real second = timeScale in-game hours / 3600 * timeScale.
		// timeScale encodes "game-hours per real-hour", so:
		//   inGameHoursPerSecond = timeScale / 3600.
		// However the spec says "timeScale 60 = 1h realtime = 1day ingame", which means:
		//   60 real minutes → 24 game hours → timeScale=60 game-hours per real-hour.
		//   inGameHoursPerRealSecond = 60 / 3600 = 1/60.
		// So: deltaTimeH = deltaSeconds * timeScale / 3600.
		const float deltaHours = deltaSeconds * (m_timeScale / 3600.0f);
		m_timeOfDay += deltaHours;

		// Wrap to [0, 24).
		while (m_timeOfDay >= 24.0f) m_timeOfDay -= 24.0f;

		ComputeState();
	}

	// -------------------------------------------------------------------------
	// DayNightCycle::SetTime
	// -------------------------------------------------------------------------

	void DayNightCycle::SetTime(float hours)
	{
		while (hours >= 24.0f) hours -= 24.0f;
		while (hours <   0.0f) hours += 24.0f;
		m_timeOfDay = hours;
		ComputeState();
		LOG_INFO(Render, "[DayNightCycle] SetTime → {:.2f}h", m_timeOfDay);
	}

	/// Met a jour le timeScale (secondes reelles par heure in-game). Borne a
	/// [0.1, 1000.0] pour eviter les problemes de division ou wraparound. Appele
	/// par le panneau "Atmosphere" de l'editeur monde quand l'utilisateur deplace
	/// le slider de vitesse du temps.
	void DayNightCycle::SetTimeScale(float realSecondsPerHour)
	{
		if (realSecondsPerHour < 0.1f) realSecondsPerHour = 0.1f;
		if (realSecondsPerHour > 1000.0f) realSecondsPerHour = 1000.0f;
		m_timeScale = realSecondsPerHour;
		LOG_INFO(Render, "[DayNightCycle] SetTimeScale → {:.2f}s/h", m_timeScale);
	}

	// -------------------------------------------------------------------------
	// DayNightCycle::ComputeState
	// -------------------------------------------------------------------------
	//
	// Celestial mechanics (simplified, as specified in ticket):
	//
	//   sunElevation = sin(timeOfDay * π / 12 − π/2)
	//
	// This gives:
	//   t=0h  (midnight) → elevation = sin(−π/2)   = −1   (directly below)
	//   t=6h  (sunrise)  → elevation = sin(0)       =  0   (on horizon)
	//   t=12h (noon)     → elevation = sin(π/2)     = +1   (directly above)
	//   t=18h (sunset)   → elevation = sin(π)       =  0   (on horizon)
	//   t=24h (midnight) → elevation = sin(3π/2)    = −1   (directly below)
	//
	// Azimuth sweeps from dawn azimuth to dusk azimuth over the daytime arc.
	// Moon is the sun offset by 12 h (opposite side).
	//
	// -------------------------------------------------------------------------

	void DayNightCycle::ComputeState()
	{
		m_state.timeOfDay = m_timeOfDay;

		// ---- Sun elevation (per spec) ----------------------------------------
		const float sunElevation = std::sin(m_timeOfDay * kPi / 12.0f - kPi / 2.0f);

		// ---- Azimuth (linear sweep east→west across daytime arc) ------------
		// Maps time 6h→18h (daytime) onto azimuth dawn→dusk.
		const float dayFraction = Clamp((m_timeOfDay - 6.0f) / 12.0f, 0.0f, 1.0f);
		const float sunAzimuth  = kAzimuthDawn + (kAzimuthDusk - kAzimuthDawn) * dayFraction;

		// ---- Directions soleil & lune (toujours calculées, jour comme nuit) ----
		const bool isSunUp = (sunElevation > 0.0f);
		m_state.isDaytime  = isSunUp;

		// Soleil.
		DirFromElevAzimuth(sunElevation, sunAzimuth, m_state.sunDir);

		// Lune = soleil décalé de 12 h (arc opposé).
		const float moonTime    = (m_timeOfDay + 12.0f >= 24.0f)
		                        ? m_timeOfDay - 12.0f : m_timeOfDay + 12.0f;
		const float moonElev    = std::sin(moonTime * kPi / 12.0f - kPi / 2.0f);
		const float moonDayFrac = Clamp((moonTime - 6.0f) / 12.0f, 0.0f, 1.0f);
		const float moonAzimuth = kAzimuthDawn + (kAzimuthDusk - kAzimuthDawn) * moonDayFrac;
		DirFromElevAzimuth(moonElev, moonAzimuth, m_state.moonDir);

		// Lumière directionnelle active = soleil le jour, lune la nuit.
		const float* active = isSunUp ? m_state.sunDir : m_state.moonDir;
		m_state.lightDir[0] = active[0];
		m_state.lightDir[1] = active[1];
		m_state.lightDir[2] = active[2];

		// ---- Light colour and intensity ---------------------------------------
		// sunElevation in [−1, +1]; map to [0, 1] for day blend.
		const float dayT = Clamp(sunElevation, 0.0f, 1.0f);

		// Facteur jour exposé tel quel (réutilise la courbe d'élévation déjà
		// clampée) : 0 = nuit profonde, 1 = plein jour. Pilote le plafond
		// d'auto-exposition côté Engine pour assombrir la nuit.
		m_state.dayFactor = dayT;

		if (isSunUp)
		{
			// Sunrise/sunset transition zone: elevation in [0, 0.25] → warm orange.
			// Full daylight: elevation in [0.25, 1] → white.
			const float sunriseT = Clamp(sunElevation / 0.25f, 0.0f, 1.0f);
			LerpColor3(kLightColorSunrise, kLightColorNoon, sunriseT, m_state.lightColor);

			// Intensity: ramp from 0 at horizon to full 1.0 by elevation 0.1.
			const float intensityT = Clamp(sunElevation / 0.1f, 0.0f, 1.0f);
			const float intensity  = kIntensityNight + (kIntensityDay - kIntensityNight) * intensityT;
			m_state.lightColor[0] *= intensity;
			m_state.lightColor[1] *= intensity;
			m_state.lightColor[2] *= intensity;
		}
		else
		{
			// Nighttime: moonlight (dim, cold).
			//
			// Wave 4 polish (Phase 5 Lunar) : modulation par moonIllumination
			// pour qu'une pleine lune (illumination=1) eclaire ~2x plus qu'une
			// nouvelle lune (illumination=0). Coherent avec la realite physique
			// (la pleine lune apporte ~0.25 lux, la nouvelle lune ~0). On garde
			// un plancher 0.5 pour eviter une nuit completement noire en
			// nouvelle lune (l'ambient minimum + lumiere stellaire compensent).
			// Formule : moonBoost = 0.5 + illumination * 0.5 -> [0.5..1.0].
			const float moonBoost = 0.5f + m_state.moonIllumination * 0.5f;
			m_state.lightColor[0] = kLightColorMoon[0] * kIntensityNight * moonBoost;
			m_state.lightColor[1] = kLightColorMoon[1] * kIntensityNight * moonBoost;
			m_state.lightColor[2] = kLightColorMoon[2] * kIntensityNight * moonBoost;
		}

		// ---- Ambient colour --------------------------------------------------
		// Ambient scales with sun elevation; minimum kAmbientNightMin to avoid pitch black.
		const float ambientScale = kAmbientNightMin + (1.0f - kAmbientNightMin) * dayT;
		// Nuit : gris froid neutre (canal bleu ~1.3× au lieu de 2×) pour éviter
		// la dominante bleue. Le terme additif * dayT redonne du bleu le jour.
		m_state.ambientColor[0] = 0.030f * ambientScale + 0.02f * dayT;
		m_state.ambientColor[1] = 0.032f * ambientScale + 0.04f * dayT;
		m_state.ambientColor[2] = 0.040f * ambientScale + 0.06f * dayT;

		// Wave 4 polish (Phase 5 Lunar) : la nuit, on module aussi l'ambient
		// par moonIllumination. La pleine lune eclaire l'environnement de
		// maniere diffuse (ciel un peu plus clair, ombres moins noires), la
		// nouvelle lune au contraire laisse l'ambient minimum (kAmbientNightMin
		// scaled). On applique le moonBoost UNIQUEMENT si !isSunUp pour ne pas
		// affecter le rendu jour. Meme formule que pour lightColor (cf. supra).
		if (!isSunUp)
		{
			const float moonBoost = 0.5f + m_state.moonIllumination * 0.5f;
			m_state.ambientColor[0] *= moonBoost;
			m_state.ambientColor[1] *= moonBoost;
			m_state.ambientColor[2] *= moonBoost;
		}

		// ---- Sky gradient colours -------------------------------------------
		// Blend between night → dawn/dusk → noon based on sun elevation.
		if (isSunUp)
		{
			// Playtest RND-03 (20/12/2026 soir, « bande jaune en haut du ciel ») : les couleurs
			// d'aube (horizon orangé) se mêlaient au ciel de midi sur toute la journée (élévation
			// 0,2 → 1,0 : encore 37 % d'orangé à 15 h). Aube et crépuscule sur l'élévation 0 → 0,1
			// (dernière heure avant le coucher), ciel de jour complet dès 0,5 (8 h → 16 h).
			const float noonT = Clamp((sunElevation - 0.1f) / 0.4f, 0.0f, 1.0f);
			LerpColor3(kSkyZenithDawn,  kSkyZenithNoon,  noonT, m_state.skyZenith);
			LerpColor3(kSkyHorizonDawn, kSkyHorizonNoon, noonT, m_state.skyHorizon);
		}
		else
		{
			// Transition from night → dawn in the last hour before sunrise (t=5..6).
			const float preDawnT = Clamp(m_timeOfDay - 5.0f, 0.0f, 1.0f)
			                     * Clamp(1.0f - (m_timeOfDay - 18.0f), 0.0f, 1.0f);
			LerpColor3(kSkyZenithNight,  kSkyZenithDawn,  preDawnT, m_state.skyZenith);
			LerpColor3(kSkyHorizonNight, kSkyHorizonDawn, preDawnT, m_state.skyHorizon);
		}
	}

	// -------------------------------------------------------------------------
	// OnLunarPhaseChange — callback master-driven (Phase 5 Lunar)
	// -------------------------------------------------------------------------

	/// Setter idempotent : valide la phase (rejet si >= 16) et clampe
	/// l'illumination dans [0..1]. Ne touche pas a m_timeOfDay ni au reste
	/// du State (le ciel jour/nuit reste calcule par ComputeState() depuis
	/// le clock interne ; seuls moonPhase et moonIllumination sont mis a jour
	/// ici, pour servir au SkyPass via push-constants).
	void DayNightCycle::OnLunarPhaseChange(uint8_t phase, float illumination)
	{
		if (phase >= 16) return;
		m_state.moonPhase = phase;
		m_state.moonIllumination = illumination < 0.0f ? 0.0f
		                          : (illumination > 1.0f ? 1.0f : illumination);
	}

} // namespace engine::render
