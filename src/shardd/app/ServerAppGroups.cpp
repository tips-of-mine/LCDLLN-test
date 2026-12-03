// Lot 3.4 — groupes tenus par le master (décision du 03/12/2026 : groupes visibles
// d'un shard à l'autre, y compris depuis une salle instanciée du shard d'instances).
//
// Relié au master, le shard ne décide plus de la composition des groupes : les
// commandes (/invite, /leave, /loot, /kick, accepter, refuser) partent au master
// (opcode 221) ; l'état de chaque groupe revient (222) et PartySystem en tient un
// miroir avec les joueurs présents ici (soins, butin, partage d'XP inchangés), les
// membres d'un autre shard n'étant qu'affichés. Sans master : comportement local.

#include "src/shardd/app/ServerAppInternal.h"

namespace engine::server
{
	using namespace engine::server::sa_detail;

	namespace
	{
		/// Intervalle (ms) d'envoi de la vie des membres de groupe au master.
		constexpr uint64_t kGroupStatsIntervalMs = 1000u;
	}

	bool ServerApp::MasterGroupsActive() const
	{
		return m_partySystem.IsInitialized() && m_masterShardId.load(std::memory_order_relaxed) != 0u;
	}

	void ServerApp::ForwardGroupCommand(const ConnectedClient& client, engine::network::GroupCommandOp op,
		std::string_view targetName, uint8_t lootMode)
	{
		if (client.persistenceCharacterKey == 0u)
			return;
		engine::network::GroupCommandPayload cmd;
		cmd.op = op;
		cmd.accountId = client.accountId;
		cmd.characterId = client.persistenceCharacterKey;
		cmd.actorName = client.characterName;
		cmd.targetName = std::string(targetName);
		cmd.lootMode = lootMode;
		std::lock_guard lock(m_masterInboxMutex);
		m_groupCommandOutbox.push_back(std::move(cmd));
	}

	void ServerApp::EnqueueGroupState(const engine::network::GroupStatePayload& state)
	{
		std::lock_guard lock(m_masterInboxMutex);
		if (m_pendingGroupStates.size() < 4096u)
			m_pendingGroupStates.push_back(state);
	}

	void ServerApp::EnqueueGroupNotice(const engine::network::GroupNoticePayload& notice)
	{
		std::lock_guard lock(m_masterInboxMutex);
		if (m_pendingGroupNotices.size() < 4096u)
			m_pendingGroupNotices.push_back(notice);
	}

	std::vector<engine::network::GroupCommandPayload> ServerApp::TakeGroupCommands()
	{
		std::lock_guard lock(m_masterInboxMutex);
		std::vector<engine::network::GroupCommandPayload> out;
		out.swap(m_groupCommandOutbox);
		return out;
	}

	std::vector<engine::network::GroupStatsPayload> ServerApp::TakeGroupStats()
	{
		std::lock_guard lock(m_masterInboxMutex);
		std::vector<engine::network::GroupStatsPayload> out;
		out.swap(m_groupStatsOutbox);
		return out;
	}

	void ServerApp::RebuildGroupMirror(uint32_t groupId)
	{
		if (!m_partySystem.IsInitialized())
			return;
		const auto it = m_masterGroups.find(groupId);
		std::vector<PartyMember> locals;
		std::vector<PartyMember> remotes;
		uint32_t leaderId = 0;
		LootMode mode = LootMode::FreeForAll;
		if (it != m_masterGroups.end())
		{
			const engine::network::GroupStatePayload& st = it->second;
			mode = static_cast<LootMode>(st.lootMode <= 3u ? st.lootMode : 0u);
			for (const engine::network::GroupMemberWire& w : st.members)
			{
				const ConnectedClient* c = nullptr;
				for (const ConnectedClient& x : m_clients)
					if (x.persistenceCharacterKey == w.characterId)
						c = &x;
				PartyMember m;
				m.displayName = w.name;
				if (c != nullptr)
				{
					m.clientId = c->clientId;
					m.entityId = c->entityId;
					m.currentHealth = c->stats.currentHealth;
					m.maxHealth = c->stats.maxHealth;
					locals.push_back(m);
				}
				else
				{
					m.clientId = RemotePartyClientId(w.characterId);
					m.currentHealth = w.currentHealth;
					m.maxHealth = w.maxHealth;
					m.currentMana = w.currentMana;
					m.maxMana = w.maxMana;
					remotes.push_back(m);
				}
				if (w.characterId == st.leaderCharacterId)
					leaderId = m.clientId;
			}
		}
		m_partySystem.SetMirrorParty(groupId, leaderId, mode, std::move(locals), std::move(remotes));
		if (const Party* party = m_partySystem.FindPartyById(groupId); party != nullptr)
			BroadcastPartyUpdate(*party);
	}

	void ServerApp::RefreshGroupMirrorFor(const ConnectedClient& client)
	{
		if (!MasterGroupsActive())
			return;
		const auto it = m_masterGroupOfCharacter.find(client.persistenceCharacterKey);
		if (it != m_masterGroupOfCharacter.end())
			RebuildGroupMirror(it->second);
	}

	void ServerApp::ProcessGroupInbox()
	{
		std::vector<engine::network::GroupStatePayload> states;
		std::vector<engine::network::GroupNoticePayload> notices;
		{
			std::lock_guard lock(m_masterInboxMutex);
			states.swap(m_pendingGroupStates);
			notices.swap(m_pendingGroupNotices);
		}
		for (engine::network::GroupStatePayload& st : states)
		{
			// Personnages sortis d'un groupe : leur miroir local disparaît.
			std::vector<uint32_t> rebuild;
			for (const uint64_t id : st.removedCharacterIds)
			{
				const auto it = m_masterGroupOfCharacter.find(id);
				if (it == m_masterGroupOfCharacter.end())
					continue;
				const uint32_t oldGroup = it->second;
				m_masterGroupOfCharacter.erase(it);
				if (auto g = m_masterGroups.find(oldGroup); g != m_masterGroups.end())
				{
					auto& ms = g->second.members;
					ms.erase(std::remove_if(ms.begin(), ms.end(),
						[id](const engine::network::GroupMemberWire& w) { return w.characterId == id; }), ms.end());
				}
				rebuild.push_back(oldGroup);
				// Le joueur retiré, s'il est ici, reçoit un groupe vide (cadres effacés).
				for (const ConnectedClient& c : m_clients)
					if (c.persistenceCharacterKey == id)
					{
						Party empty;
						(void)SendPartyUpdate(c, empty);
					}
			}
			if (st.groupId != 0u)
			{
				for (const engine::network::GroupMemberWire& w : st.members)
					m_masterGroupOfCharacter[w.characterId] = st.groupId;
				const uint32_t gid = st.groupId;
				m_masterGroups[gid] = std::move(st);
				rebuild.push_back(gid);
			}
			std::sort(rebuild.begin(), rebuild.end());
			rebuild.erase(std::unique(rebuild.begin(), rebuild.end()), rebuild.end());
			for (const uint32_t g : rebuild)
			{
				RebuildGroupMirror(g);
				// Plus aucun membre ici : le groupe est oublié (le master le repoussera à
				// l'entrée en jeu d'un de ses membres sur ce shard).
				const auto gi = m_masterGroups.find(g);
				if (gi != m_masterGroups.end() && m_partySystem.FindPartyById(g) == nullptr)
				{
					for (const engine::network::GroupMemberWire& w : gi->second.members)
						if (const auto ci = m_masterGroupOfCharacter.find(w.characterId);
							ci != m_masterGroupOfCharacter.end() && ci->second == g)
							m_masterGroupOfCharacter.erase(ci);
					m_masterGroups.erase(gi);
				}
			}
		}
		for (const engine::network::GroupNoticePayload& n : notices)
		{
			for (ConnectedClient& c : m_clients)
			{
				if (c.persistenceCharacterKey != n.characterId)
					continue;
				if (n.kind == engine::network::GroupNoticeKind::InviteFrom)
				{
					PartyInviteNotifyMessage notify{};
					notify.inviterName = n.text;
					const std::vector<std::byte> packet = EncodePartyInviteNotify(notify);
					if (packet.empty() || !SendDatagram(c.endpoint, packet))
						LOG_WARN(Net, "[ServerApp] Invitation de groupe non envoyee (client_id={})", c.clientId);
					SendChatSystemNotice(c, n.text + " vous invite dans son groupe.");
				}
				else
				{
					SendChatSystemNotice(c, n.text);
				}
			}
		}

		// Vie des membres de groupe présents ici, vers le master (≈ 1 Hz).
		if (!MasterGroupsActive() || m_masterGroupOfCharacter.empty())
			return;
		const uint64_t nowMs = NowMonotonicMs();
		if (nowMs < m_nextGroupStatsMs)
			return;
		m_nextGroupStatsMs = nowMs + kGroupStatsIntervalMs;
		engine::network::GroupStatsPayload stats;
		for (const ConnectedClient& c : m_clients)
		{
			if (c.persistenceCharacterKey == 0u || m_masterGroupOfCharacter.count(c.persistenceCharacterKey) == 0u)
				continue;
			engine::network::GroupMemberWire w;
			w.characterId = c.persistenceCharacterKey;
			w.currentHealth = c.stats.currentHealth;
			w.maxHealth = c.stats.maxHealth;
			stats.entries.push_back(w);
			if (stats.entries.size() >= 512u)
				break;
		}
		if (!stats.entries.empty())
		{
			std::lock_guard lock(m_masterInboxMutex);
			m_groupStatsOutbox.push_back(std::move(stats));
		}
	}
}
