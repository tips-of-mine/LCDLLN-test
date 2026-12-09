#include "src/shardd/gameplay/quest/QuestEscort.h"

namespace engine::server
{
	QuestEscortStepResult QuestEscortRun::Update(const float* xs, const float* zs, size_t pointCount,
		const QuestEscortInput& input)
	{
		QuestEscortStepResult result{};
		if (m_finished || xs == nullptr || zs == nullptr || pointCount < 2u)
		{
			return result;
		}
		if (!input.npcAlive)
		{
			m_finished = true;
			result.order = QuestEscortOrder::Failed;
			return result;
		}
		// Personne à portée : le PNJ attend ; trop longtemps, l'escorte est perdue.
		if (input.participantsNear == 0u)
		{
			if (m_aloneSinceMs == 0u)
			{
				m_aloneSinceMs = input.nowMs == 0u ? 1u : input.nowMs;
			}
			if (input.nowMs - m_aloneSinceMs >= kAbandonMs)
			{
				m_finished = true;
				result.order = QuestEscortOrder::Failed;
				return result;
			}
			result.order = QuestEscortOrder::Hold;
			return result;
		}
		m_aloneSinceMs = 0u;

		if (m_nextPoint >= pointCount)
		{
			m_nextPoint = pointCount - 1u; // garde-fou : ne devrait pas arriver avant Arrived
		}
		const float dx = xs[m_nextPoint] - input.npcX;
		const float dz = zs[m_nextPoint] - input.npcZ;
		if (dx * dx + dz * dz <= kArriveRadiusM * kArriveRadiusM)
		{
			result.pointReached = true;
			result.reachedPoint = m_nextPoint;
			if (m_nextPoint + 1u >= pointCount)
			{
				m_finished = true;
				result.order = QuestEscortOrder::Arrived;
				return result;
			}
			++m_nextPoint;
		}
		result.order = QuestEscortOrder::MoveTo;
		result.targetX = xs[m_nextPoint];
		result.targetZ = zs[m_nextPoint];
		return result;
	}
}
