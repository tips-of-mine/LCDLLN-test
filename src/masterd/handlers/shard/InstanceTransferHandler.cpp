#include "src/masterd/handlers/shard/InstanceTransferHandler.h"

#include "src/masterd/session/SessionCharacterMap.h"
#include "src/masterd/shards/ShardRegistry.h"
#include "src/masterd/shards/ShardTransferRegistry.h"
#include "src/shared/core/Log.h"
#include "src/shared/network/NetServer.h"
#include "src/shared/network/ProtocolV1Constants.h"
#include "src/shared/network/ShardPayloads.h"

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

	void InstanceTransferHandler::HandleShardPacket(uint32_t connId, const uint8_t* payload, size_t payloadSize)
	{
		using namespace engine::network;
		if (m_server == nullptr || m_registry == nullptr || m_charMap == nullptr || m_transfers == nullptr)
			return;
		// La connexion doit être celle d'un shard enregistré (jamais celle d'un client).
		const std::optional<uint32_t> sourceShard = m_registry->FindShardByConnection(connId);
		if (!sourceShard)
		{
			LOG_WARN(Net, "[InstanceTransfer] demande hors connexion de shard ignoree (connId={})", connId);
			return;
		}
		std::optional<InstanceTransferPayload> req = ParseInstanceTransferPayload(payload, payloadSize);
		if (!req)
		{
			LOG_WARN(Net, "[InstanceTransfer] charge utile invalide (shard_id={})", *sourceShard);
			return;
		}
		req->sourceShardId = *sourceShard;
		if (req->direction == InstanceTransferDirection::Rejoin)
			return; // réservé au master
		if (req->direction == InstanceTransferDirection::Return)
			m_transfers->ClearSticky(req->characterId);

		// Renvoi au demandeur : il garde le joueur (exemplaire local, ou reste sur place).
		auto bounce = [&](const char* why) {
			InstanceTransferPayload back = *req;
			back.targetShardId = *sourceShard;
			const auto pkt = BuildInstanceTransferPacket(kOpcodeMasterToShardInstanceArrival, back);
			if (!pkt.empty())
				m_server->Send(connId, pkt);
			LOG_INFO(Net, "[InstanceTransfer] transfert garde sur place (shard_id={}, character_id={}, raison={})",
				*sourceShard, req->characterId, why);
		};

		// Le joueur doit être en jeu sur ce compte (session master vivante).
		const std::optional<uint32_t> clientConn = m_charMap->FindConnByCharacterId(req->characterId);
		const auto info = clientConn ? m_charMap->GetByConnId(*clientConn) : std::nullopt;
		if (!clientConn || !info || info->accountId != req->accountId)
		{
			bounce("session absente");
			return;
		}

		// Shard d'arrivée.
		std::optional<ShardInfo> target;
		if (req->direction == InstanceTransferDirection::ToInstance)
		{
			target = m_registry->SelectInstanceShard();
		}
		else if (req->targetShardId != 0u)
		{
			target = m_registry->GetShard(req->targetShardId);
			if (target && (target->state != ShardState::Online || target->role != ShardRole::World))
				target.reset();
		}
		if (!target || target->shard_id == *sourceShard || target->udp_endpoint.empty())
		{
			bounce(req->direction == InstanceTransferDirection::ToInstance ? "aucun shard d'instances" : "shard d'origine indisponible");
			return;
		}
		const std::optional<uint32_t> targetConn = m_registry->GetShardConnection(target->shard_id);
		if (!targetConn)
		{
			bounce("shard d'arrivee sans connexion");
			return;
		}

		// 1) contexte au shard d'arrivée, 2) transfert attendu, 3) client prévenu.
		InstanceTransferPayload arrival = *req;
		arrival.targetShardId = target->shard_id;
		const auto arrivalPkt = BuildInstanceTransferPacket(kOpcodeMasterToShardInstanceArrival, arrival);
		if (arrivalPkt.empty() || !m_server->Send(*targetConn, arrivalPkt))
		{
			bounce("envoi au shard d'arrivee impossible");
			return;
		}
		m_transfers->Add(req->characterId, req->accountId, target->shard_id, NowSteadyMs());
		if (req->direction == InstanceTransferDirection::ToInstance)
			m_transfers->SetSticky(arrival, NowSteadyMs());
		else
			m_transfers->ClearSticky(req->characterId);
		ShardTransferNotificationPayload note;
		note.targetShardId = target->shard_id;
		note.udpEndpoint = target->udp_endpoint;
		note.reason = req->direction == InstanceTransferDirection::ToInstance ? ShardTransferReason::EnterInstance
			: ShardTransferReason::LeaveInstance;
		const auto notePkt = BuildShardTransferNotificationPacket(note);
		const bool sent = !notePkt.empty() && m_server->Send(*clientConn, notePkt);
		LOG_INFO(Net, "[InstanceTransfer] {} (character_id={}, shard {} -> {}, modele='{}', client_prevenu={})",
			req->direction == InstanceTransferDirection::ToInstance ? "entree d'exemplaire" : "retour d'exemplaire",
			req->characterId, *sourceShard, target->shard_id, req->templateId, sent);
	}

	void InstanceTransferHandler::MaybeRejoinAfterEnterWorld(uint32_t clientConn, uint64_t accountId, uint64_t characterId)
	{
		using namespace engine::network;
		if (m_server == nullptr || m_registry == nullptr || m_transfers == nullptr)
			return;
		const uint64_t nowMs = NowSteadyMs();
		std::optional<InstanceTransferPayload> sticky = m_transfers->FindSticky(characterId, nowMs);
		if (!sticky || sticky->accountId != accountId)
			return;
		const std::optional<ShardInfo> target = m_registry->GetShard(sticky->targetShardId);
		const std::optional<uint32_t> targetConn = target ? m_registry->GetShardConnection(target->shard_id) : std::nullopt;
		if (!target || target->state != ShardState::Online || target->udp_endpoint.empty() || !targetConn)
		{
			m_transfers->ClearSticky(characterId); // shard d'instances tombé : le joueur reste devant la porte
			return;
		}
		InstanceTransferPayload rejoin = *sticky;
		rejoin.direction = InstanceTransferDirection::Rejoin;
		const auto pkt = BuildInstanceTransferPacket(kOpcodeMasterToShardInstanceArrival, rejoin);
		if (pkt.empty() || !m_server->Send(*targetConn, pkt))
			return;
		m_transfers->Add(characterId, accountId, target->shard_id, nowMs);
		ShardTransferNotificationPayload note{ target->shard_id, target->udp_endpoint, ShardTransferReason::EnterInstance };
		const auto notePkt = BuildShardTransferNotificationPacket(note);
		const bool sent = !notePkt.empty() && m_server->Send(clientConn, notePkt);
		LOG_INFO(Net, "[InstanceTransfer] reconnexion : retour vers l'exemplaire (character_id={}, shard {}, client_prevenu={})",
			characterId, target->shard_id, sent);
	}
}
