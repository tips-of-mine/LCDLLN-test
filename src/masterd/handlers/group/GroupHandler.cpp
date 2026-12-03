#include "src/masterd/handlers/group/GroupHandler.h"

#include "src/masterd/shards/ShardRegistry.h"
#include "src/shared/core/Log.h"
#include "src/shared/network/NetServer.h"
#include "src/shared/network/ProtocolV1Constants.h"
#include "src/shared/network/ShardPayloads.h"

#include <algorithm>
#include <chrono>
#include <optional>

namespace engine::server
{
	namespace
	{
		uint64_t NowSteadyMs()
		{
			return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
				std::chrono::steady_clock::now().time_since_epoch()).count());
		}
	}

	void GroupHandler::SendToShard(uint32_t shardId, const std::vector<uint8_t>& packet)
	{
		if (m_server == nullptr || m_registry == nullptr || shardId == 0u || packet.empty())
			return;
		if (const std::optional<uint32_t> conn = m_registry->GetShardConnection(shardId))
			(void)m_server->Send(*conn, packet);
	}

	void GroupHandler::Notify(uint64_t characterId, bool inviteFrom, std::string_view text)
	{
		const uint32_t shard = m_directory.ShardOf(characterId);
		if (shard == 0u)
			return;
		engine::network::GroupNoticePayload n;
		n.characterId = characterId;
		n.kind = inviteFrom ? engine::network::GroupNoticeKind::InviteFrom : engine::network::GroupNoticeKind::Info;
		n.text = std::string(text);
		SendToShard(shard, engine::network::BuildGroupNoticePacket(n));
	}

	void GroupHandler::PushGroup(uint32_t groupId, const std::vector<uint64_t>& removed)
	{
		engine::network::GroupStatePayload st;
		std::vector<uint32_t> shards;
		if (const groups::DirectoryGroup* g = m_directory.FindGroup(groupId); g != nullptr)
		{
			st.groupId = g->id;
			st.leaderCharacterId = g->leaderCharacterId;
			st.lootMode = g->lootMode;
			for (const groups::DirectoryMember& m : g->members)
			{
				st.members.push_back({ m.characterId, m.name, m.shardId, m.currentHealth, m.maxHealth, m.currentMana, m.maxMana });
				if (m.shardId != 0u)
					shards.push_back(m.shardId);
			}
		}
		for (const uint64_t id : removed)
		{
			st.removedCharacterIds.push_back(id);
			if (const uint32_t s = m_directory.ShardOf(id); s != 0u)
				shards.push_back(s);
		}
		std::sort(shards.begin(), shards.end());
		shards.erase(std::unique(shards.begin(), shards.end()), shards.end());
		const std::vector<uint8_t> packet = engine::network::BuildGroupStatePacket(st);
		for (const uint32_t s : shards)
			SendToShard(s, packet);
	}

	void GroupHandler::HandleCommand(uint32_t connId, const uint8_t* payload, size_t payloadSize)
	{
		std::lock_guard lock(m_mutex);
		using namespace engine::network;
		if (m_registry == nullptr)
			return;
		const std::optional<uint32_t> shard = m_registry->FindShardByConnection(connId);
		if (!shard)
		{
			LOG_WARN(Net, "[Groupes] commande hors connexion de shard ignoree (connId={})", connId);
			return;
		}
		const std::optional<GroupCommandPayload> cmd = ParseGroupCommandPayload(payload, payloadSize);
		if (!cmd)
		{
			LOG_WARN(Net, "[Groupes] commande illisible (shard_id={})", *shard);
			return;
		}
		// Le shard parle pour ses propres joueurs : l'auteur joue sur ce shard.
		(void)m_directory.SetPresence(cmd->characterId, cmd->accountId, cmd->actorName, *shard);
		const uint64_t nowMs = NowSteadyMs();
		groups::DirectoryChange change;
		switch (cmd->op)
		{
		case GroupCommandOp::Invite:
		{
			uint64_t invitee = 0;
			change = m_directory.Invite(cmd->characterId, cmd->targetName, nowMs, invitee);
			if (change.ok)
			{
				Notify(invitee, true, m_directory.NameOf(cmd->characterId));
				Notify(cmd->characterId, false, "Invitation envoyée à " + m_directory.NameOf(invitee) + ".");
			}
			break;
		}
		case GroupCommandOp::Accept:
			change = m_directory.Accept(cmd->characterId, nowMs);
			break;
		case GroupCommandOp::Decline:
			if (const uint64_t inviter = m_directory.Decline(cmd->characterId); inviter != 0u)
				Notify(inviter, false, m_directory.NameOf(cmd->characterId) + " a décliné votre invitation.");
			change.ok = true;
			break;
		case GroupCommandOp::Kick:
			change = m_directory.Kick(cmd->characterId, cmd->targetName);
			break;
		case GroupCommandOp::Leave:
			change = m_directory.Leave(cmd->characterId);
			break;
		case GroupCommandOp::SetLootMode:
			change = m_directory.SetLootMode(cmd->characterId, cmd->lootMode);
			break;
		}
		if (!change.ok && !change.message.empty())
			Notify(cmd->characterId, false, change.message);
		for (const uint32_t g : change.touchedGroups)
			PushGroup(g, change.removedCharacters);
		if (change.touchedGroups.empty() && !change.removedCharacters.empty())
			PushGroup(0u, change.removedCharacters);
		LOG_INFO(Net, "[Groupes] commande {} (character_id={}, shard_id={}) : {}", static_cast<int>(cmd->op),
			cmd->characterId, *shard, change.ok ? "ok" : change.message);
	}

	void GroupHandler::HandleStats(uint32_t connId, const uint8_t* payload, size_t payloadSize)
	{
		std::lock_guard lock(m_mutex);
		if (m_registry == nullptr)
			return;
		const std::optional<uint32_t> shard = m_registry->FindShardByConnection(connId);
		if (!shard)
			return;
		const auto stats = engine::network::ParseGroupStatsPayload(payload, payloadSize);
		if (!stats)
			return;
		std::vector<uint32_t> touched;
		for (const engine::network::GroupMemberWire& e : stats->entries)
		{
			// Seules les fiches des joueurs de ce shard sont acceptées.
			if (m_directory.ShardOf(e.characterId) != *shard)
				continue;
			if (const uint32_t g = m_directory.UpdateStats(e.characterId, e.currentHealth, e.maxHealth, e.currentMana, e.maxMana);
				g != 0u)
				touched.push_back(g);
		}
		std::sort(touched.begin(), touched.end());
		touched.erase(std::unique(touched.begin(), touched.end()), touched.end());
		for (const uint32_t g : touched)
			PushGroup(g, {});
	}

	void GroupHandler::OnPresence(uint64_t characterId, uint64_t accountId, std::string_view name, uint32_t shardId)
	{
		std::lock_guard lock(m_mutex);
		if (const uint32_t g = m_directory.SetPresence(characterId, accountId, name, shardId); g != 0u)
			PushGroup(g, {});
	}

	void GroupHandler::OnOffline(uint64_t characterId)
	{
		std::lock_guard lock(m_mutex);
		if (const uint32_t g = m_directory.SetOffline(characterId); g != 0u)
			PushGroup(g, {});
	}
}
