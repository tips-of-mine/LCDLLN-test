#include "src/shared/core/Time.h"

#include <algorithm>
#include <chrono>
#include <cstdio>

namespace engine::core
{
	uint64_t Time::NowTicks()
	{
		using namespace std::chrono;
		return static_cast<uint64_t>(duration_cast<nanoseconds>(steady_clock::now().time_since_epoch()).count());
	}

	Time::Time(uint32_t fpsWindowSize)
		: m_windowSize(std::max<uint32_t>(1, fpsWindowSize))
		, m_windowDeltas(m_windowSize, 0.0)
	{
		m_lastTicks = NowTicks();
	}

	void Time::BeginFrame()
	{
		const uint64_t nowTicks = NowTicks();
		uint64_t diff = (nowTicks >= m_lastTicks) ? (nowTicks - m_lastTicks) : 0;
		m_lastTicks = nowTicks;
		AdvanceWithRawDelta(static_cast<double>(diff) * 1e-9);
	}

	void Time::SetDeltaSmoothingFrames(uint32_t frames)
	{
		m_smoothFrames = frames <= 1u ? 0u : std::min<uint32_t>(frames, 16u);
		m_smoothRing.assign(m_smoothFrames, 0.0);
		m_smoothCount = 0;
		m_smoothCursor = 0;
		m_timeDebt = 0.0;
	}

	void Time::AdvanceWithRawDelta(double rawSeconds)
	{
		// MET-01 (02/01/2027) : la chaîne de présentation rend des pas de 1 puis 31 ms alors que
		// l'écran tourne à 60 i/s. Le seul rapport de 2,5 prenait chaque pas de 31 ms pour un à-coup
		// et le rendait tel quel : le personnage avançait par saccades. Il faut aussi 60 ms.
		constexpr double kHitchSeconds = 0.060;
		const double seconds = std::clamp(rawSeconds, 0.0, m_maxDeltaSeconds);
		m_rawPairSeconds = m_frameIndex > 0u ? 0.5 * (m_rawSeconds + seconds) : seconds;
		m_rawSeconds = seconds;
		m_deltaSeconds = seconds;
		if (m_smoothFrames > 1u)
		{
			// Moyenne des pas précédents : référence pour reconnaître un vrai à-coup.
			double prevSum = 0.0;
			for (uint32_t i = 0; i < m_smoothCount; ++i)
				prevSum += m_smoothRing[i];
			const double prevAvg = m_smoothCount > 0u ? prevSum / static_cast<double>(m_smoothCount) : seconds;
			m_smoothRing[m_smoothCursor] = seconds;
			m_smoothCursor = (m_smoothCursor + 1u) % m_smoothFrames;
			m_smoothCount = std::min(m_smoothCount + 1u, m_smoothFrames);
			double sum = 0.0;
			for (uint32_t i = 0; i < m_smoothCount; ++i)
				sum += m_smoothRing[i];
			const double avg = sum / static_cast<double>(m_smoothCount);
			if (m_smoothCount >= 3u && seconds > kHitchSeconds && seconds > prevAvg * 2.5)
			{
				// Vrai à-coup (chargement, fenêtre déplacée) : pas brut, rien à rattraper ; il
				// sort aussi de la moyenne (sinon les images suivantes seraient trop longues).
				m_timeDebt = 0.0;
				const uint32_t last = (m_smoothCursor + m_smoothFrames - 1u) % m_smoothFrames;
				m_smoothRing[last] = prevAvg;
			}
			else
			{
				// Moyenne + rattrapage progressif de l'écart cumulé (temps total exact).
				const double out = std::clamp(avg + m_timeDebt * 0.06, 0.0, m_maxDeltaSeconds);
				m_timeDebt = std::clamp(m_timeDebt + seconds - out, -0.05, 0.05);
				m_deltaSeconds = out;
			}
		}

		// Sliding window FPS smoothing: maintain sum of deltas for up to m_windowSize frames.
		if (m_windowCount < m_windowSize)
		{
			m_windowDeltas[m_windowCursor] = m_deltaSeconds;
			m_sumWindowSeconds += m_deltaSeconds;
			++m_windowCount;
		}
		else
		{
			m_sumWindowSeconds -= m_windowDeltas[m_windowCursor];
			m_windowDeltas[m_windowCursor] = m_deltaSeconds;
			m_sumWindowSeconds += m_deltaSeconds;
		}

		m_windowCursor = (m_windowCursor + 1) % m_windowSize;

		if (m_sumWindowSeconds > 0.0)
		{
			m_fps = static_cast<double>(m_windowCount) / m_sumWindowSeconds;
		}
		else
		{
			m_fps = 0.0;
		}

		++m_frameIndex;
	}

	void Time::EndFrame()
	{
		// Intentionally empty: `BeginFrame()` computes delta based on monotonic time.
	}

	double Time::DeltaSeconds() const
	{
		return m_deltaSeconds;
	}

	double Time::FPS() const
	{
		return m_fps;
	}

	uint64_t Time::FrameIndex() const
	{
		return m_frameIndex;
	}

	void Time::SetMaxDeltaSeconds(double maxDeltaSeconds)
	{
		m_maxDeltaSeconds = std::max(0.0, maxDeltaSeconds);
	}
}

