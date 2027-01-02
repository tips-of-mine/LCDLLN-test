#pragma once

#include <cstdint>
#include <vector>

namespace engine::core
{
	class Time final
	{
	public:
		/// Return current monotonic ticks in nanoseconds (arbitrary epoch).
		static uint64_t NowTicks();

		/// Construct a frame timer with an FPS smoothing window.
		explicit Time(uint32_t fpsWindowSize = 120);

		/// Mark the start of a new frame (updates delta + frameIndex + FPS smoothing).
		void BeginFrame();

		/// Mark the end of a frame (currently a no-op, kept for symmetry/extension).
		void EndFrame();

		/// Delta time of the most recent frame in seconds (clamped, never negative).
		double DeltaSeconds() const;

		/// Durée réelle moyenne (s) des deux dernières images, sans lissage : diagnostic des
		/// saccades. Deux images, car la présentation alterne des pas très courts et doubles.
		double RawPairSeconds() const { return m_rawPairSeconds; }

		/// Smoothed FPS computed over the configured window.
		double FPS() const;

		/// Current frame index (increments on each `BeginFrame()`).
		uint64_t FrameIndex() const;

		/// Set maximum allowed delta (seconds) used for clamping.
		void SetMaxDeltaSeconds(double maxDeltaSeconds);

		/// Playtest du 18/12/2026 (images saccadées, dt alternant 7,7 / 25,7 ms à 60 i/s) — lissage
		/// du pas de temps sur \p frames images (0 ou 1 = désactivé, défaut). Avec la synchro
		/// verticale, l'écran affiche une image toutes les 16,7 ms mais le temps mesuré au début
		/// de l'image oscille selon l'attente de la chaîne de présentation : animer avec ce pas
		/// brut fait trembler les mouvements. Le pas lissé est la moyenne des derniers pas bruts ;
		/// un écart cumulé est rendu peu à peu (le temps total reste exact) et un vrai à-coup
		/// (pas brut > 60 ms et > 2,5 × la moyenne) passe tel quel. Client seulement (le serveur ne l'active pas).
		void SetDeltaSmoothingFrames(uint32_t frames);

		/// Avance d'une image avec un pas brut donné (secondes) : même calcul que BeginFrame()
		/// sans lire l'horloge. Sert aux tests (time_smoothing_tests).
		void AdvanceWithRawDelta(double rawSeconds);

	private:
		uint32_t m_windowSize = 120;
		double m_maxDeltaSeconds = 0.1;

		uint64_t m_frameIndex = 0;
		double m_deltaSeconds = 0.0;
		double m_fps = 0.0;

		uint64_t m_lastTicks = 0;

		double m_sumWindowSeconds = 0.0;
		uint32_t m_windowCount = 0;
		uint32_t m_windowCursor = 0;
		std::vector<double> m_windowDeltas;

		uint32_t m_smoothFrames = 0;        ///< taille de la moyenne glissante du pas (0 = brut)
		std::vector<double> m_smoothRing;   ///< derniers pas bruts (bornés)
		uint32_t m_smoothCount = 0;
		uint32_t m_smoothCursor = 0;
		double m_rawSeconds = 0.0;
		double m_rawPairSeconds = 0.0;
		double m_timeDebt = 0.0;            ///< pas brut cumulé − pas lissé cumulé (s)
	};
}

