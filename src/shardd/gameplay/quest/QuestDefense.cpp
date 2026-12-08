// Déroulement d'une défense de quête — voir QuestDefense.h.

#include "src/shardd/gameplay/quest/QuestDefense.h"

namespace engine::server
{
	QuestDefenseStepResult QuestDefenseRun::Update(size_t waveCount, uint32_t waveIntervalSeconds,
		const QuestDefenseInput& input)
	{
		QuestDefenseStepResult result;
		if (m_finished || waveCount == 0)
		{
			return result;
		}

		if (!m_started)
		{
			// La défense ne commence qu'à l'arrivée d'un participant vivant.
			if (input.livingParticipants == 0)
			{
				return result;
			}
			m_started = true;
			m_nextWave = 1;
			m_lastWaveMs = input.nowMs;
			result.order = QuestDefenseOrder::SpawnWave;
			result.waveIndex = 0;
			return result;
		}

		// Plus personne de vivant : la défense est perdue au bout du délai de grâce.
		if (input.livingParticipants == 0)
		{
			if (m_emptySinceMs == 0)
			{
				m_emptySinceMs = input.nowMs;
			}
			if (input.nowMs - m_emptySinceMs >= kGraceMs)
			{
				m_finished = true;
				result.order = QuestDefenseOrder::Failed;
			}
			return result;
		}
		m_emptySinceMs = 0;

		if (m_nextWave < waveCount)
		{
			const uint64_t intervalMs = static_cast<uint64_t>(waveIntervalSeconds) * 1000ULL;
			if (input.aliveMobs == 0 || input.nowMs - m_lastWaveMs >= intervalMs)
			{
				result.order = QuestDefenseOrder::SpawnWave;
				result.waveIndex = m_nextWave;
				++m_nextWave;
				m_lastWaveMs = input.nowMs;
			}
			return result;
		}

		if (input.aliveMobs == 0)
		{
			m_finished = true;
			result.order = QuestDefenseOrder::Succeeded;
		}
		return result;
	}
}
