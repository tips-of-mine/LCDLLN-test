// Lot 4 (10/12/2026) — opérations multifactions : voir OperationRuntime.h.
#include "src/shardd/gameplay/operation/OperationRuntime.h"

#include "src/shared/core/Config.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace engine::server
{
	size_t OperationDef::MissionIndexOf(std::string_view missionId) const
	{
		for (size_t i = 0; i < missions.size(); ++i)
			if (missions[i].id == missionId) return i;
		return OperationCatalog::kNone;
	}

	std::string OperationQuestTarget(std::string_view operationId, std::string_view missionId)
	{
		std::string out(kOperationTargetPrefix);
		out += operationId;
		out += ':';
		out += missionId;
		return out;
	}

	bool OperationCatalog::AddFromText(std::string_view json, std::string& outError, std::string& outWarning)
	{
		engine::core::Config c;
		if (!c.LoadFromString(json)) { outError = "operations: JSON invalide"; return false; }
		if (c.GetInt("schema_version", 0) != 1) { outError = "operations: schema_version 1 attendu"; return false; }
		auto bounded = [&](const std::string& key, int64_t fallback, int64_t lo, int64_t hi) {
			return static_cast<uint32_t>(std::clamp<int64_t>(c.GetInt(key, fallback), lo, hi));
		};
		// Un identifiant entre dans une cible "operation:<op>:<mission>" : ni ':' ni espace.
		auto validId = [](const std::string& id) {
			return !id.empty() && id.size() <= 48u && id.find(':') == std::string::npos && id.find(' ') == std::string::npos;
		};
		for (int i = 0; i < kMaxOperations; ++i)
		{
			const std::string b = std::format("operations[{}].", i);
			if (!c.Has(b + "id") && !c.Has(b + "world")) break;
			OperationDef d;
			d.id = c.GetString(b + "id", "");
			d.name = c.GetString(b + "name", d.id);
			d.world = c.GetString(b + "world", "");
			d.areaSpot = c.GetString(b + "area_spot", "");
			d.objectArchetypeId = bounded(b + "object.archetype", 0, 0, 999'999);
			d.objectName = c.GetString(b + "object.name", "l'objet");
			d.durationSeconds = bounded(b + "duration_seconds", 600, 30, 7200);
			d.cooldownSeconds = bounded(b + "cooldown_seconds", 300, 0, 86400);
			d.carrySeconds = bounded(b + "carry_seconds", 20, 3, 600);
			d.repickSeconds = bounded(b + "repick_seconds", 20, 0, 600);
			d.returnSeconds = bounded(b + "return_seconds", 45, 5, 3600);
			for (int m = 0; m < kMaxMissions; ++m)
			{
				const std::string mb = std::format("{}missions[{}].", b, m);
				if (!c.Has(mb + "id") && !c.Has(mb + "goal")) break;
				OperationMissionDef md;
				md.id = c.GetString(mb + "id", "");
				md.label = c.GetString(mb + "label", md.id);
				const std::string goal = c.GetString(mb + "goal", "");
				bool ok = validId(md.id) && d.MissionIndexOf(md.id) == kNone;
				if (goal == "deliver")
				{
					md.goal = OperationGoal::Deliver;
					md.deliverySpot = c.GetString(mb + "delivery_spot", "");
					ok = ok && !md.deliverySpot.empty();
				}
				else if (goal == "hold")
				{
					md.goal = OperationGoal::Hold;
					md.holdSeconds = bounded(mb + "hold_seconds", 0, 0, 3600);
					ok = ok && md.holdSeconds != 0u;
				}
				else if (goal == "deny")
				{
					md.goal = OperationGoal::Deny;
				}
				else
				{
					ok = false;
				}
				if (!ok)
				{
					outWarning += std::format("operations: opération '{}' : mission {} ignorée (identifiant, but ou donnée du but) ; ", d.id, m);
					continue;
				}
				d.missions.push_back(std::move(md));
			}
			if (!validId(d.id) || d.world.empty() || d.areaSpot.empty() || d.objectArchetypeId == 0u || d.missions.empty()
				|| IndexOf(d.id) != kNone)
			{
				outWarning += std::format("operations: opération {} ignorée (identifiant, carte, aire, objet, missions ou doublon) ; ", i);
				continue;
			}
			m_defs.push_back(std::move(d));
		}
		return true;
	}

	size_t OperationCatalog::IndexOf(std::string_view id) const
	{
		for (size_t i = 0; i < m_defs.size(); ++i)
			if (m_defs[i].id == id) return i;
		return kNone;
	}

	OperationRun::OperationRun(const OperationDef* def, double restX, double restY, double restZ)
		: m_def(def), m_restX(restX), m_restY(restY), m_restZ(restZ)
	{
		m_outcomes.assign(def->missions.size(), OperationMissionOutcome::Open);
		m_holdMs.assign(def->missions.size(), 0u);
	}

	OperationMissionOutcome OperationRun::Outcome(size_t mission) const
	{
		return mission < m_outcomes.size() ? m_outcomes[mission] : OperationMissionOutcome::Failed;
	}

	uint32_t OperationRun::HoldSeconds(size_t mission) const
	{
		return mission < m_holdMs.size() ? static_cast<uint32_t>(m_holdMs[mission] / 1000u) : 0u;
	}

	uint32_t OperationRun::SecondsLeft(uint64_t nowMs) const
	{
		if (m_phase != OperationPhase::Running) return 0u;
		const uint64_t endMs = m_startedMs + static_cast<uint64_t>(m_def->durationSeconds) * 1000u;
		return nowMs >= endMs ? 0u : static_cast<uint32_t>((endMs - nowMs + 999u) / 1000u);
	}

	uint32_t OperationRun::CooldownLeft(uint64_t nowMs) const
	{
		if (m_phase != OperationPhase::Cooldown) return 0u;
		const uint64_t endMs = m_endedMs + static_cast<uint64_t>(m_def->cooldownSeconds) * 1000u;
		return nowMs >= endMs ? 0u : static_cast<uint32_t>((endMs - nowMs + 999u) / 1000u);
	}

	size_t OperationRun::MissionOf(uint64_t characterId) const
	{
		const auto it = m_participants.find(characterId);
		return it != m_participants.end() ? it->second : OperationCatalog::kNone;
	}

	bool OperationRun::AllDecided() const
	{
		return std::none_of(m_outcomes.begin(), m_outcomes.end(),
			[](OperationMissionOutcome o) { return o == OperationMissionOutcome::Open; });
	}

	void OperationRun::Place(OperationObjectState state, double x, double y, double z, uint64_t nowMs,
		std::vector<OperationEvent>& events)
	{
		m_object = state;
		m_carrier = 0;
		m_objX = x; m_objY = y; m_objZ = z;
		m_droppedMs = nowMs;
		OperationEvent e;
		e.kind = OperationEvent::Kind::ObjectPlaced;
		e.x = x; e.y = y; e.z = z;
		events.push_back(std::move(e));
	}

	bool OperationRun::Start(uint64_t nowMs, std::vector<OperationEvent>& events)
	{
		if (m_phase != OperationPhase::Idle) return false;
		m_phase = OperationPhase::Running;
		m_startedMs = nowMs;
		m_lastTickMs = nowMs;
		m_participants.clear();
		m_lockedUntil.clear();
		std::fill(m_outcomes.begin(), m_outcomes.end(), OperationMissionOutcome::Open);
		std::fill(m_holdMs.begin(), m_holdMs.end(), 0u);
		OperationEvent started;
		started.kind = OperationEvent::Kind::Started;
		events.push_back(std::move(started));
		Place(OperationObjectState::AtRest, m_restX, m_restY, m_restZ, nowMs, events);
		return true;
	}

	bool OperationRun::Enroll(uint64_t characterId, size_t mission)
	{
		if (m_phase != OperationPhase::Running || mission >= m_def->missions.size() || characterId == 0u) return false;
		m_participants.try_emplace(characterId, mission);
		return true;
	}

	OperationTakeResult OperationRun::Take(uint64_t characterId, uint64_t nowMs, std::vector<OperationEvent>& events)
	{
		if (m_phase != OperationPhase::Running) return OperationTakeResult::NotRunning;
		const size_t mission = MissionOf(characterId);
		if (mission == OperationCatalog::kNone) return OperationTakeResult::NotEnrolled;
		if (m_outcomes[mission] != OperationMissionOutcome::Open) return OperationTakeResult::MissionDone;
		if (m_object == OperationObjectState::Carried) return OperationTakeResult::AlreadyCarried;
		if (m_object != OperationObjectState::AtRest && m_object != OperationObjectState::Dropped) return OperationTakeResult::NotThere;
		if (const auto lock = m_lockedUntil.find(characterId); lock != m_lockedUntil.end() && nowMs < lock->second)
			return OperationTakeResult::Locked;
		m_object = OperationObjectState::Carried;
		m_carrier = characterId;
		m_takenMs = nowMs;
		OperationEvent e;
		e.kind = OperationEvent::Kind::ObjectTaken;
		e.characterId = characterId;
		e.mission = mission;
		events.push_back(std::move(e));
		return OperationTakeResult::Taken;
	}

	void OperationRun::Release(uint64_t characterId, double x, double y, double z, std::string_view reason, uint64_t nowMs,
		std::vector<OperationEvent>& events)
	{
		if (m_object != OperationObjectState::Carried || m_carrier != characterId) return;
		m_lockedUntil[characterId] = nowMs + static_cast<uint64_t>(m_def->repickSeconds) * 1000u;
		OperationEvent e;
		e.kind = OperationEvent::Kind::ObjectDropped;
		e.characterId = characterId;
		e.mission = MissionOf(characterId);
		e.x = x; e.y = y; e.z = z;
		e.reason = std::string(reason);
		events.push_back(std::move(e));
		Place(OperationObjectState::Dropped, x, y, z, nowMs, events);
	}

	void OperationRun::Decide(size_t mission, bool success, std::vector<OperationEvent>& events)
	{
		if (mission >= m_outcomes.size() || m_outcomes[mission] != OperationMissionOutcome::Open) return;
		m_outcomes[mission] = success ? OperationMissionOutcome::Succeeded : OperationMissionOutcome::Failed;
		OperationEvent e;
		e.kind = success ? OperationEvent::Kind::MissionSucceeded : OperationEvent::Kind::MissionFailed;
		e.mission = mission;
		events.push_back(std::move(e));
	}

	void OperationRun::End(std::string_view reason, uint64_t nowMs, std::vector<OperationEvent>& events)
	{
		if (m_phase != OperationPhase::Running) return;
		// Missions encore ouvertes : « empêcher » réussit si rien n'a été livré, le reste échoue.
		const bool delivered = m_object == OperationObjectState::Delivered;
		for (size_t i = 0; i < m_outcomes.size(); ++i)
			Decide(i, !delivered && m_def->missions[i].goal == OperationGoal::Deny, events);
		m_phase = OperationPhase::Cooldown;
		m_endedMs = nowMs;
		if (!delivered) m_object = OperationObjectState::Absent;
		m_carrier = 0;
		OperationEvent e;
		e.kind = OperationEvent::Kind::Ended;
		e.reason = std::string(reason);
		events.push_back(std::move(e));
	}

	void OperationRun::CarrierAt(double x, double y, double z, uint64_t nowMs, std::vector<OperationEvent>& events)
	{
		if (m_phase != OperationPhase::Running || m_object != OperationObjectState::Carried) return;
		m_objX = x; m_objY = y; m_objZ = z;
		const size_t mission = MissionOf(m_carrier);
		if (mission == OperationCatalog::kNone) return;
		const OperationMissionDef& md = m_def->missions[mission];
		if (md.goal != OperationGoal::Deliver || m_outcomes[mission] != OperationMissionOutcome::Open) return;
		const double dx = x - md.deliveryX, dz = z - md.deliveryZ;
		if (dx * dx + dz * dz > static_cast<double>(md.deliveryRadiusM) * static_cast<double>(md.deliveryRadiusM)) return;
		// Livré : la mission du porteur réussit, l'opération est close.
		m_object = OperationObjectState::Delivered;
		Decide(mission, true, events);
		End("delivered", nowMs, events);
	}

	void OperationRun::Tick(uint64_t nowMs, std::vector<OperationEvent>& events)
	{
		if (m_phase == OperationPhase::Cooldown)
		{
			if (nowMs >= m_endedMs + static_cast<uint64_t>(m_def->cooldownSeconds) * 1000u)
			{
				m_phase = OperationPhase::Idle;
				m_object = OperationObjectState::Absent;
				m_participants.clear();
				m_lockedUntil.clear();
				OperationEvent e;
				e.kind = OperationEvent::Kind::Reopened;
				events.push_back(std::move(e));
			}
			return;
		}
		if (m_phase != OperationPhase::Running) return;
		// Pas de temps borné : un long arrêt du shard ne crédite pas des minutes d'un coup.
		const uint64_t previousMs = m_lastTickMs;
		m_lastTickMs = nowMs;

		if (m_object == OperationObjectState::Carried)
		{
			const uint64_t carrier = m_carrier;
			const size_t mission = MissionOf(carrier);
			// Cumul « garder en main » de la mission du porteur.
			if (mission != OperationCatalog::kNone && m_def->missions[mission].goal == OperationGoal::Hold
				&& m_outcomes[mission] == OperationMissionOutcome::Open)
			{
				// Temps porté depuis le dernier tick (ou depuis la prise si elle est plus récente).
				const uint64_t sinceMs = std::max(previousMs, m_takenMs);
				m_holdMs[mission] += std::min<uint64_t>(nowMs > sinceMs ? nowMs - sinceMs : 0u, 2000u);
				if (m_holdMs[mission] >= static_cast<uint64_t>(m_def->missions[mission].holdSeconds) * 1000u)
				{
					Decide(mission, true, events);
					// Sa mission est finie : l'objet lui échappe, les autres peuvent le prendre.
					Release(carrier, m_objX, m_objY, m_objZ, "done", nowMs, events);
				}
			}
			// Port trop long : l'objet tombe aux pieds du porteur.
			if (m_object == OperationObjectState::Carried
				&& nowMs >= m_takenMs + static_cast<uint64_t>(m_def->carrySeconds) * 1000u)
				Release(carrier, m_objX, m_objY, m_objZ, "limit", nowMs, events);
		}
		else if (m_object == OperationObjectState::Dropped
			&& nowMs >= m_droppedMs + static_cast<uint64_t>(m_def->returnSeconds) * 1000u)
		{
			OperationEvent e;
			e.kind = OperationEvent::Kind::ObjectReturned;
			events.push_back(std::move(e));
			Place(OperationObjectState::AtRest, m_restX, m_restY, m_restZ, nowMs, events);
		}

		if (AllDecided())
			End("complete", nowMs, events);
		else if (nowMs >= m_startedMs + static_cast<uint64_t>(m_def->durationSeconds) * 1000u)
			End("timeout", nowMs, events);
	}
}
