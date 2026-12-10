#include "src/shardd/gameplay/quest/QuestStealth.h"

#include <algorithm>
#include <cmath>

namespace engine::server
{
	bool InVisionCone(float gx, float gz, float yawRadians, float visionDegrees, float rangeMeters, float tx, float tz)
	{
		const float dx = tx - gx;
		const float dz = tz - gz;
		const float distSq = dx * dx + dz * dz;
		if (distSq > rangeMeters * rangeMeters)
		{
			return false;
		}
		// Au contact, le garde sent la présence quelle que soit sa direction.
		if (distSq <= 0.25f || visionDegrees >= 360.0f)
		{
			return true;
		}
		const float dist = std::sqrt(distSq);
		// Avant du garde : (sin yaw, cos yaw), convention atan2(vx, vz) de MoveMobTowards.
		const float cosAngle = (dx * std::sin(yawRadians) + dz * std::cos(yawRadians)) / dist;
		const float halfRad = std::clamp(visionDegrees, 0.0f, 360.0f) * 0.5f * 3.14159265358979f / 180.0f;
		return cosAngle >= std::cos(halfRad);
	}

	float StealthRange(float rangeMeters, bool crouched)
	{
		return crouched ? rangeMeters * 0.5f : rangeMeters;
	}

	bool StealthGauge::Update(uint32_t dtMs, bool seen)
	{
		if (m_detected)
		{
			return false;
		}
		if (seen)
		{
			m_level = std::min(1.0f, m_level + static_cast<float>(dtMs) / static_cast<float>(kFillMs));
			if (m_level >= 1.0f)
			{
				m_detected = true;
				return true;
			}
		}
		else
		{
			m_level = std::max(0.0f, m_level - static_cast<float>(dtMs) / static_cast<float>(kDrainMs));
		}
		return false;
	}

	bool ZoneAlert::OnDetected(uint64_t guardKey, uint64_t nowMs)
	{
		switch (m_state)
		{
		case ZoneAlertState::Calm:
			m_state = ZoneAlertState::Raised;
			m_raiser = guardKey;
			m_sinceMs = nowMs;
			return false;
		case ZoneAlertState::Raised:
			if (guardKey == m_raiser)
			{
				return false; // le même garde repère un second joueur : l'alarme suit son délai
			}
			m_state = ZoneAlertState::General;
			m_raiser = 0;
			m_sinceMs = nowMs;
			return true;
		case ZoneAlertState::General:
			return false;
		}
		return false;
	}

	bool ZoneAlert::Update(uint64_t nowMs, bool raiserAlive)
	{
		if (m_state == ZoneAlertState::Raised)
		{
			if (!raiserAlive)
			{
				// Le garde a été réduit au silence avant de donner l'alarme.
				m_state = ZoneAlertState::Calm;
				m_raiser = 0;
				m_sinceMs = 0;
				return false;
			}
			if (nowMs - m_sinceMs >= kAlarmDelayMs)
			{
				m_state = ZoneAlertState::General;
				m_raiser = 0;
				m_sinceMs = nowMs;
				return true;
			}
		}
		else if (m_state == ZoneAlertState::General && nowMs - m_sinceMs >= kGeneralMs)
		{
			m_state = ZoneAlertState::Calm;
			m_sinceMs = 0;
		}
		return false;
	}

	uint32_t ZoneAlert::SecondsToAlarm(uint64_t nowMs) const
	{
		if (m_state != ZoneAlertState::Raised)
		{
			return 0;
		}
		const uint64_t elapsed = nowMs - m_sinceMs;
		if (elapsed >= kAlarmDelayMs)
		{
			return 0;
		}
		return static_cast<uint32_t>((kAlarmDelayMs - elapsed + 999u) / 1000u);
	}
}
