// CMB-09 / CMB-10 (02/01/2027) — PNJ paisibles que l'on peut frapper et tuer, gardes qui les vengent.
//
// Un PNJ « mortel » (behavior.mortal) n'est pas une cible de combat : ni butin, ni expérience, ni
// dégâts de zone. Frappé volontairement, il avertit, puis fuit ; à sa mort, les gardes proches
// (behavior.guard) attaquent l'agresseur. Règles pures : NpcReaction.h.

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
		constexpr float kGuardCallMeters = 45.0f;    ///< gardes alertés autour du mort
		constexpr float kGuardPursuitMeters = 60.0f; ///< au-delà, ils abandonnent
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
		if (mob.guard && StartGuardFight(mob, attacker))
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

	bool ServerApp::StartGuardFight(MobEntity& guard, const ConnectedClient& attacker)
	{
		const ambient::RoutineDefinition* routine = FindMobRoutine(guard);
		if (routine != nullptr && routine->realHeight)
			return false; // garde d'une ville-tour : ne quitte pas son palier
		if (!guard.guardFight)
		{
			guard.guardFight = true;
			guard.guardAnchorX = guard.positionMetersX;
			guard.guardAnchorZ = guard.positionMetersZ;
			guard.moveSpeedMetersPerSecond = kGuardRunSpeedMps;
			guard.npcNextSpeechTick = m_currentTick + static_cast<uint32_t>(kSpeechSeconds * static_cast<float>(m_tickHz));
			NpcSay(guard, npc_reaction::GuardLine(guard.entityId));
			LOG_INFO(Net, "[ServerApp] Garde en colère (mob_entity_id={}, client_id={})", guard.entityId, attacker.clientId);
		}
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
				> kGuardPursuitMeters * kGuardPursuitMeters)
		{
			guard.guardFight = false;
			ResetMobThreat(guard);
			SetMobAiState(guard, MobAiState::Idle); // sa ronde reprend d'ici
			RestoreNpcPace(guard);
			ambient::ResetProgressWatch(guard.routine);
			return;
		}
		if (TryMobAttackPlayer(guard, *target))
			return;
		const float dx = target->positionMetersX - guard.positionMetersX;
		const float dz = target->positionMetersZ - guard.positionMetersZ;
		const float distance = std::sqrt(dx * dx + dz * dz);
		const float stop = std::max(1.0f, guard.combat.attackRangeMeters * 0.8f);
		if (distance > stop)
		{
			const float ratio = (distance - stop) / distance;
			(void)MoveMobTowards(guard, guard.positionMetersX + dx * ratio, guard.positionMetersZ + dz * ratio);
		}
		else
		{
			guard.velocityMetersPerSecondX = 0.0f;
			guard.velocityMetersPerSecondZ = 0.0f;
		}
	}

	void ServerApp::CallGuards(const MobEntity& victim, const ConnectedClient& attacker)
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
			if (called < kMaxGuards && StartGuardFight(*guard, attacker))
				++called;
		LOG_INFO(Net, "[ServerApp] PNJ tué (mob_entity_id={}, archetype={}, client_id={}, gardes={})",
			victim.entityId, victim.archetypeId, attacker.clientId, called);
	}
}
