// CMB-09 / CMB-10 (02/01/2027) — PNJ paisibles que l'on peut frapper et tuer, gardes qui les vengent.
//
// Un PNJ « mortel » (behavior.mortal) n'est pas une cible de combat : ni butin, ni expérience, ni
// dégâts de zone. Frappé volontairement, il avertit, puis fuit vers la garde en appelant à l'aide :
// les gardes proches (behavior.guard) accourent et menacent ; un coup de trop ou un mort, et ils
// attaquent. CMB-11 : les poules ont un propriétaire, qui finit par crier au voleur.
// Règles pures : NpcReaction.h.

#include "src/shardd/app/ServerApp.h"
#include "src/shardd/app/ServerAppInternal.h"

#include "src/shardd/gameplay/creature/NpcReaction.h"
#include "src/shared/core/Log.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>
#include <vector>

namespace engine::server
{
	using namespace engine::server::sa_detail;

	namespace
	{
		constexpr float kHearingMeters = 30.0f;      ///< portée d'une réplique
		constexpr float kFleeSpeedMps = 3.6f;
		constexpr float kGuardRunSpeedMps = 5.2f;
		constexpr float kFleeSeconds = 9.0f;
		constexpr float kCalmSeconds = 25.0f;        ///< sans coup reçu : il oublie et se soigne
		constexpr float kSpeechSeconds = 2.5f;       ///< au plus une réplique dans ce délai
		constexpr float kGuardCallMeters = 110.0f;    ///< gardes alertés autour de la victime
		constexpr float kGuardPursuitMeters = 150.0f; ///< au-delà de leur poste, ils abandonnent
		constexpr float kGuardWarnDistance = 3.5f;    ///< distance à laquelle un garde qui menace s'arrête
		constexpr float kGuardWarnSeconds = 20.0f;    ///< durée de la menace, course comprise
		constexpr float kOwnerMeters = 60.0f;         ///< portée de vue du propriétaire d'une bête
		constexpr size_t kMaxGuards = 4;
	}

	bool ServerApp::IsPeacefulTo(const MobEntity& mob, const ConnectedClient& attacker) const
	{
		if (!mob.mortal || mob.attackable)
			return false;
		const CreatureArchetype* arch = m_archetypeLibrary.Find(mob.archetypeId);
		return arch == nullptr || !arch->IsHostileTo(attacker.raceId, attacker.factionId);
	}

	void ServerApp::NpcSay(const MobEntity& mob, std::string_view text)
	{
		const CreatureArchetype* arch = m_archetypeLibrary.Find(mob.archetypeId);
		ChatRelayMessage line{};
		line.channel = static_cast<uint8_t>(engine::net::ChatChannel::Say);
		line.senderEntityId = mob.entityId;
		line.timestampUnixMs = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
			std::chrono::system_clock::now().time_since_epoch()).count());
		line.senderDisplay = arch != nullptr ? arch->name : "PNJ";
		line.text.assign(text.begin(), text.end());
		for (const ConnectedClient& client : m_clients)
			if (client.hasReplicatedState && engine::world::cells::SameMap(client.zoneId, mob.zoneId)
				&& DistanceSquaredXZ(client.positionMetersX, client.positionMetersZ, mob.positionMetersX, mob.positionMetersZ)
					<= kHearingMeters * kHearingMeters)
				(void)SendChatRelay(client, line);
	}

	void ServerApp::RestoreNpcPace(MobEntity& mob)
	{
		const CreatureArchetype* arch = m_archetypeLibrary.Find(mob.archetypeId);
		mob.moveSpeedMetersPerSecond = arch != nullptr && arch->moveSpeedMetersPerSecond > 0.0f ? arch->moveSpeedMetersPerSecond
			: m_defaultMobMoveSpeed;
		if (arch != nullptr)
			mob.combat.damagePerHit = arch->damage;
		mob.velocityMetersPerSecondX = 0.0f;
		mob.velocityMetersPerSecondZ = 0.0f;
	}

	void ServerApp::OnPeacefulNpcHit(MobEntity& mob, const ConnectedClient& attacker)
	{
		namespace nr = npc_reaction;
		const uint32_t hz = static_cast<uint32_t>(m_tickHz);
		++mob.npcHits;
		mob.npcLastHitTick = m_currentTick;
		// Un garde frappé riposte aussitôt : il n'a pas à fuir.
		if (mob.guard && StartGuardFight(mob, attacker, /*warning*/ false, nr::GuardLine(mob.entityId)))
			return;
		const bool flee = nr::Respond(mob.npcHits, mob.stats.currentHealth, mob.stats.maxHealth) == nr::Response::Flee;
		if (m_currentTick >= mob.npcNextSpeechTick || (flee && mob.aiState != MobAiState::Flee))
		{
			mob.npcNextSpeechTick = m_currentTick + static_cast<uint32_t>(kSpeechSeconds * static_cast<float>(hz));
			NpcSay(mob, flee ? nr::FleeLine(mob.entityId) : nr::WarnLine(mob.npcHits, mob.entityId));
		}
		// Un PNJ sur les paliers d'une ville-tour ne quitte pas son chemin : il tomberait dans le vide.
		const ambient::RoutineDefinition* routine = FindMobRoutine(mob);
		if (flee && (routine == nullptr || !routine->realHeight))
		{
			mob.fleeFromEntityId = attacker.entityId;
			mob.fleeUntilTick = m_currentTick + static_cast<uint32_t>(kFleeSeconds * static_cast<float>(hz));
			mob.moveSpeedMetersPerSecond = kFleeSpeedMps;
			SetMobAiState(mob, MobAiState::Flee);
			// La garde entend l'appel : elle accourt pour menacer, puis frappe si l'on insiste.
			CallGuards(mob, attacker, /*warning*/ !nr::GuardsStrike(mob.npcHits), /*theft*/ false);
			return;
		}
		// Il s'arrête et fait face.
		mob.routine.pauseUntilTick = std::max(mob.routine.pauseUntilTick, m_currentTick + 3u * hz);
		mob.velocityMetersPerSecondX = 0.0f;
		mob.velocityMetersPerSecondZ = 0.0f;
		mob.yawRadians = std::atan2(attacker.positionMetersX - mob.positionMetersX, attacker.positionMetersZ - mob.positionMetersZ);
	}

	bool ServerApp::UpdateNpcReaction(MobEntity& mob)
	{
		if (mob.guardFight)
		{
			StepGuardFight(mob);
			return true;
		}
		if (mob.ambient && mob.aiState == MobAiState::Flee)
		{
			const ConnectedClient* from = FindClientByEntityId(mob.fleeFromEntityId);
			if (m_currentTick >= mob.fleeUntilTick || from == nullptr || !engine::world::cells::SameMap(from->zoneId, mob.zoneId))
			{
				// Il reprend sa journée d'où il est (routine ou agenda), sans retour imposé.
				mob.fleeFromEntityId = 0;
				SetMobAiState(mob, MobAiState::Idle);
				RestoreNpcPace(mob);
				ambient::ResetProgressWatch(mob.routine);
				return false;
			}
			float ax = mob.positionMetersX - from->positionMetersX;
			float az = mob.positionMetersZ - from->positionMetersZ;
			const float len = std::sqrt(ax * ax + az * az);
			if (len < 1e-3f) { ax = 1.0f; az = 0.0f; } else { ax /= len; az /= len; }
			// Il court vers le garde le plus proche, sans repasser par l'agresseur.
			if (const MobEntity* guard = FindNearestGuard(mob); guard != nullptr)
				npc_reaction::FleeTowards(ax, az, guard->positionMetersX - mob.positionMetersX, guard->positionMetersZ - mob.positionMetersZ);
			(void)MoveMobTowards(mob, mob.positionMetersX + ax * 6.0f, mob.positionMetersZ + az * 6.0f);
			return true;
		}
		if (mob.npcHits != 0u && m_currentTick - mob.npcLastHitTick > static_cast<uint32_t>(kCalmSeconds * static_cast<float>(m_tickHz)))
		{
			mob.npcHits = 0u;
			mob.stats.currentHealth = mob.stats.maxHealth;
		}
		return false;
	}

	bool ServerApp::StartGuardFight(MobEntity& guard, const ConnectedClient& attacker, bool warning, std::string_view line)
	{
		const ambient::RoutineDefinition* routine = FindMobRoutine(guard);
		if (routine != nullptr && routine->realHeight)
			return false; // garde d'une ville-tour : ne quitte pas son palier
		const bool starts = !guard.guardFight;
		const bool strikesNow = guard.guardFight && guard.guardWarning && !warning;
		if (starts)
		{
			guard.guardFight = true;
			guard.guardAnchorX = guard.positionMetersX;
			guard.guardAnchorZ = guard.positionMetersZ;
			guard.moveSpeedMetersPerSecond = kGuardRunSpeedMps;
		}
		if (starts || strikesNow)
		{
			guard.guardWarning = warning;
			guard.npcNextSpeechTick = m_currentTick + static_cast<uint32_t>(kSpeechSeconds * static_cast<float>(m_tickHz));
			NpcSay(guard, line);
			LOG_INFO(Net, "[ServerApp] Garde alerté (mob_entity_id={}, client_id={}, menace={})", guard.entityId, attacker.clientId, warning);
		}
		if (guard.guardWarning)
			guard.guardWarnUntilTick = m_currentTick + static_cast<uint32_t>(kGuardWarnSeconds * static_cast<float>(m_tickHz));
		guard.combat.damagePerHit = npc_reaction::GuardDamage(guard.combat.damagePerHit, attacker.stats.maxHealth,
			static_cast<float>(m_config.GetDouble("server.npc.guard_damage_share", 0.07)));
		const auto known = std::find_if(guard.threatTable.begin(), guard.threatTable.end(),
			[&attacker](const ThreatEntry& e) { return e.entityId == attacker.entityId; });
		if (known == guard.threatTable.end())
			guard.threatTable.push_back(ThreatEntry{ attacker.entityId, 1u });
		else
			++known->threat;
		RefreshMobAggroTarget(guard);
		SetMobAiState(guard, MobAiState::Aggro);
		return true;
	}

	void ServerApp::StepGuardFight(MobEntity& guard)
	{
		RefreshMobAggroTarget(guard);
		ConnectedClient* target = guard.aggroTargetEntityId != 0 ? FindClientByEntityId(guard.aggroTargetEntityId) : nullptr;
		if (target == nullptr || DistanceSquaredXZ(target->positionMetersX, target->positionMetersZ, guard.guardAnchorX, guard.guardAnchorZ)
				> kGuardPursuitMeters * kGuardPursuitMeters
			|| (guard.guardWarning && m_currentTick >= guard.guardWarnUntilTick))
		{
			guard.guardFight = false;
			guard.guardWarning = false;
			ResetMobThreat(guard);
			SetMobAiState(guard, MobAiState::Idle); // sa ronde reprend d'ici
			RestoreNpcPace(guard);
			ambient::ResetProgressWatch(guard.routine);
			return;
		}
		if (!guard.guardWarning && TryMobAttackPlayer(guard, *target))
			return;
		const float dx = target->positionMetersX - guard.positionMetersX;
		const float dz = target->positionMetersZ - guard.positionMetersZ;
		const float distance = std::sqrt(dx * dx + dz * dz);
		const float stop = guard.guardWarning ? kGuardWarnDistance : std::max(1.0f, guard.combat.attackRangeMeters * 0.8f);
		if (distance > stop)
		{
			const float ratio = (distance - stop) / distance;
			(void)MoveMobTowards(guard, guard.positionMetersX + dx * ratio, guard.positionMetersZ + dz * ratio);
		}
		else
		{
			guard.velocityMetersPerSecondX = 0.0f;
			guard.velocityMetersPerSecondZ = 0.0f;
			if (distance > 1e-3f)
				guard.yawRadians = std::atan2(dx, dz);
		}
	}

	const MobEntity* ServerApp::FindNearestGuard(const MobEntity& mob) const
	{
		const MobEntity* best = nullptr;
		float bestD2 = kGuardCallMeters * kGuardCallMeters;
		for (const MobEntity& other : m_mobs)
		{
			if (!other.guard || &other == &mob || other.pendingDespawn || other.scheduleRetired
				|| (other.stateFlags & kEntityStateDead) != 0u || !engine::world::cells::SameMap(other.zoneId, mob.zoneId))
				continue;
			const float d2 = DistanceSquaredXZ(other.positionMetersX, other.positionMetersZ, mob.positionMetersX, mob.positionMetersZ);
			if (d2 <= bestD2) { bestD2 = d2; best = &other; }
		}
		return best;
	}

	void ServerApp::OnLivestockKilled(const MobEntity& animal, ConnectedClient& thief)
	{
		namespace nr = npc_reaction;
		MobEntity* owner = nullptr;
		float bestD2 = kOwnerMeters * kOwnerMeters;
		for (MobEntity& mob : m_mobs)
		{
			if (!mob.ambient || !mob.mortal || mob.guard || mob.pendingDespawn || mob.scheduleRetired || mob.aiState == MobAiState::Flee
				|| (mob.stateFlags & kEntityStateDead) != 0u || !engine::world::cells::SameMap(mob.zoneId, animal.zoneId))
				continue;
			const float d2 = DistanceSquaredXZ(mob.positionMetersX, mob.positionMetersZ, animal.positionMetersX, animal.positionMetersZ);
			if (d2 <= bestD2) { bestD2 = d2; owner = &mob; }
		}
		if (owner == nullptr)
			return; // ni vu ni connu
		const uint32_t hz = static_cast<uint32_t>(m_tickHz);
		if (thief.livestockThefts != 0u && m_currentTick - thief.lastTheftTick > nr::kTheftMemorySeconds * hz)
			thief.livestockThefts = 0u;
		++thief.livestockThefts;
		thief.lastTheftTick = m_currentTick;
		// Il s'arrête, se tourne vers le voleur et parle ; au-delà de 30 m, le joueur est prévenu par le chat.
		owner->routine.pauseUntilTick = std::max(owner->routine.pauseUntilTick, m_currentTick + 4u * hz);
		owner->velocityMetersPerSecondX = 0.0f;
		owner->velocityMetersPerSecondZ = 0.0f;
		owner->yawRadians = std::atan2(thief.positionMetersX - owner->positionMetersX, thief.positionMetersZ - owner->positionMetersZ);
		const nr::TheftResponse response = nr::RespondToTheft(thief.livestockThefts);
		const std::string_view line = nr::TheftLine(response, owner->entityId);
		if (bestD2 <= kHearingMeters * kHearingMeters)
			NpcSay(*owner, line);
		else
			SendChatSystemNotice(thief, std::string("Une voix au loin : « ") + std::string(line) + " »");
		LOG_INFO(Net, "[ServerApp] Bête d'élevage volée (client_id={}, mob_entity_id={}, vols={})",
			thief.clientId, animal.entityId, thief.livestockThefts);
		if (response != nr::TheftResponse::Grumble)
			CallGuards(*owner, thief, /*warning*/ response == nr::TheftResponse::CallGuards, /*theft*/ true);
	}

	void ServerApp::CallGuards(const MobEntity& victim, const ConnectedClient& attacker, bool warning, bool theft)
	{
		std::vector<std::pair<float, MobEntity*>> guards;
		for (MobEntity& mob : m_mobs)
		{
			if (!mob.guard || &mob == &victim || mob.pendingDespawn || mob.scheduleRetired || (mob.stateFlags & kEntityStateDead) != 0u
				|| !engine::world::cells::SameMap(mob.zoneId, victim.zoneId))
				continue;
			const float d2 = DistanceSquaredXZ(mob.positionMetersX, mob.positionMetersZ, victim.positionMetersX, victim.positionMetersZ);
			if (d2 <= kGuardCallMeters * kGuardCallMeters)
				guards.emplace_back(d2, &mob);
		}
		std::sort(guards.begin(), guards.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
		size_t called = 0;
		for (const auto& [d2, guard] : guards)
		{
			const std::string_view line = theft ? npc_reaction::GuardTheftLine(warning, guard->entityId)
				: warning ? npc_reaction::GuardWarnLine(guard->entityId) : npc_reaction::GuardLine(guard->entityId);
			if (called < kMaxGuards && StartGuardFight(*guard, attacker, warning, line))
				++called;
		}
		LOG_INFO(Net, "[ServerApp] Gardes appelés (mob_entity_id={}, archetype={}, client_id={}, menace={}, vol={}, gardes={})",
			victim.entityId, victim.archetypeId, attacker.clientId, warning, theft, called);
	}
}
