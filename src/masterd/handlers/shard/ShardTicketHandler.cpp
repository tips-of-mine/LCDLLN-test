#include "src/masterd/handlers/shard/ShardTicketHandler.h"
#include "src/shared/network/NetServer.h"
#include "src/masterd/shards/ShardRegistry.h"
#include "src/masterd/session/SessionManager.h"
#include "src/masterd/session/ConnectionSessionMap.h"
#include "src/masterd/account/AccountStore.h"
#include "src/masterd/handlers/terms/TermsRepository.h"
#include "src/masterd/session/SessionCharacterMap.h"
#include "src/shared/security/ShardTicketCrypto.h"
#include "src/shared/network/ShardTicketPayloads.h"
#include "src/shared/network/ProtocolV1Constants.h"
#include "src/shared/network/ErrorPacket.h"
#include "src/shared/network/NetErrorCode.h"
#include "src/shared/core/Log.h"

#include <openssl/rand.h>

#include <chrono>
#include <cstdio>
#include <cstring>

namespace engine::server
{
	void ShardTicketHandler::SetServer(NetServer* server) { m_server = server; }
	void ShardTicketHandler::SetShardRegistry(ShardRegistry* registry) { m_registry = registry; }
	void ShardTicketHandler::SetSessionManager(SessionManager* sessionManager) { m_sessionManager = sessionManager; }
	void ShardTicketHandler::SetConnectionSessionMap(ConnectionSessionMap* map) { m_connSessionMap = map; }
	void ShardTicketHandler::SetAccountStore(AccountStore* store) { m_accountStore = store; }
	void ShardTicketHandler::SetTermsRepository(TermsRepository* repo) { m_termsRepository = repo; }
	void ShardTicketHandler::SetSecret(std::string secret) { m_secret = std::move(secret); }

	void ShardTicketHandler::HandlePacket(uint32_t connId, uint16_t opcode, uint32_t requestId, uint64_t sessionIdHeader,
		const uint8_t* payload, size_t payloadSize)
	{
		using namespace engine::network;
		LOG_DEBUG(Server, "[TICKET_SRV] HandlePacket connId={} opcode={}", connId, opcode);
		if (opcode != kOpcodeRequestShardTicket)
			return;
		if (!m_server || !m_registry || !m_sessionManager || !m_connSessionMap)
		{
			LOG_WARN(Core, "[ShardTicketHandler] HandlePacket: dependencies not set");
			return;
		}
		if (m_secret.empty())
		{
			LOG_WARN(Core, "[ShardTicketHandler] REQUEST_SHARD_TICKET rejected: no secret (connId={})", connId);
			auto pkt = BuildErrorPacket(NetErrorCode::BAD_REQUEST, "shard ticket not configured", requestId, sessionIdHeader);
			if (!pkt.empty())
				m_server->Send(connId, pkt);
			return;
		}
		auto sessionOpt = m_connSessionMap->GetSessionId(connId);
		if (!sessionOpt)
		{
			LOG_WARN(Core, "[ShardTicketHandler] REQUEST_SHARD_TICKET rejected: not authenticated (connId={})", connId);
			auto pkt = BuildErrorPacket(NetErrorCode::INVALID_CREDENTIALS, "login required", requestId, sessionIdHeader);
			if (!pkt.empty())
				m_server->Send(connId, pkt);
			return;
		}
		auto accountOpt = m_sessionManager->GetAccountId(*sessionOpt);
		if (!accountOpt)
		{
			LOG_WARN(Core, "[ShardTicketHandler] REQUEST_SHARD_TICKET rejected: session invalid (connId={})", connId);
			auto pkt = BuildErrorPacket(NetErrorCode::INVALID_CREDENTIALS, "session invalid", requestId, sessionIdHeader);
			if (!pkt.empty())
				m_server->Send(connId, pkt);
			return;
		}
		if (m_accountStore)
		{
			auto rec = m_accountStore->FindByAccountId(*accountOpt);
			if (rec && !rec->email.empty() && !rec->email_verified)
			{
				LOG_WARN(Core, "[ShardTicketHandler] REQUEST_SHARD_TICKET rejected: email not verified (connId={} account={})", connId, *accountOpt);
				auto pkt = BuildErrorPacket(NetErrorCode::EMAIL_VERIFICATION_REQUIRED, "email verification required", requestId, sessionIdHeader);
				if (!pkt.empty())
					m_server->Send(connId, pkt);
				return;
			}
		}
		if (m_termsRepository && m_termsRepository->IsEnforced() && m_termsRepository->HasPendingTerms(*accountOpt))
		{
			LOG_WARN(Core, "[ShardTicketHandler] REQUEST_SHARD_TICKET rejected: CGU / terms not accepted (connId={} account={})", connId, *accountOpt);
			auto pkt = BuildErrorPacket(NetErrorCode::TERMS_ACCEPTANCE_REQUIRED, "terms acceptance required", requestId, sessionIdHeader);
			if (!pkt.empty())
				m_server->Send(connId, pkt);
			return;
		}
		auto req = ParseRequestShardTicketPayload(payload, payloadSize);
		if (!req)
		{
			LOG_WARN(Core, "[ShardTicketHandler] REQUEST_SHARD_TICKET invalid payload (connId={})", connId);
			auto pkt = BuildErrorPacket(NetErrorCode::BAD_REQUEST, "invalid payload", requestId, sessionIdHeader);
			if (!pkt.empty())
				m_server->Send(connId, pkt);
			return;
		}
		// ETAPE5.3 — arrêt ordonné en cours : plus de nouvelle entrée sur un shard.
		if (m_admissionBlocked && m_admissionBlocked())
		{
			LOG_INFO(Core, "[ShardTicketHandler] REQUEST_SHARD_TICKET refusé : arrêt du serveur en cours (connId={})", connId);
			auto pkt = BuildErrorPacket(NetErrorCode::SERVER_LIST_UNAVAILABLE, "server shutting down", requestId, sessionIdHeader);
			if (!pkt.empty())
				m_server->Send(connId, pkt);
			return;
		}
		// ADM.9 — serveur fermé aux joueurs (/closed on) : seul le personnel obtient un ticket.
		if (m_accountGate && m_accountGate(*accountOpt))
		{
			LOG_INFO(Core, "[ShardTicketHandler] REQUEST_SHARD_TICKET refusé : serveur fermé aux joueurs (account={})", *accountOpt);
			auto pkt = BuildErrorPacket(NetErrorCode::SERVER_LIST_UNAVAILABLE, "server closed", requestId, sessionIdHeader);
			if (!pkt.empty())
				m_server->Send(connId, pkt);
			return;
		}
		auto shardOpt = m_registry->GetShard(req->target_shard_id);
		// v1.0.146 : un shard d'instances ne se rejoint que par transfert (EnterWorld ciblé).
		if (!shardOpt || shardOpt->state != ShardState::Online || shardOpt->role == engine::network::ShardRole::Instances)
		{
			LOG_WARN(Core, "[ShardTicketHandler] REQUEST_SHARD_TICKET shard unavailable (connId={} target={})", connId, req->target_shard_id);
			auto pkt = BuildErrorPacket(NetErrorCode::BAD_REQUEST, "shard unavailable", requestId, sessionIdHeader);
			if (!pkt.empty())
				m_server->Send(connId, pkt);
			return;
		}
		engine::network::ShardTicketId ticket_id;
		if (RAND_bytes(ticket_id.data(), static_cast<int>(ticket_id.size())) != 1)
		{
			LOG_ERROR(Core, "[ShardTicketHandler] RAND_bytes failed (connId={})", connId);
			auto pkt = BuildErrorPacket(NetErrorCode::INTERNAL_ERROR, "ticket creation failed", requestId, sessionIdHeader);
			if (!pkt.empty())
				m_server->Send(connId, pkt);
			return;
		}
		uint64_t now_sec = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::seconds>(
			std::chrono::system_clock::now().time_since_epoch()).count());
		uint64_t expires_at = now_sec + static_cast<uint64_t>(m_validity_sec);
		// TA.3 : lie le ticket au personnage actif de la connexion (peuplé à l'EnterWorld).
		// Si le client n'a pas encore fait EnterWorld, character_id reste 0 → le shard
		// refusera le Hello (fail-closed) plutôt que de laisser usurper un personnage.
		uint64_t character_id = 0;
		if (m_charMap != nullptr)
		{
			if (auto info = m_charMap->GetByConnId(connId))
				character_id = info->characterId;
			// ETAPE5.1 — shard réellement rejoint par cette connexion (mort du shard ⇒
			// le client est prévenu, cf. SessionCharacterMap::TakeByShard).
			m_charMap->NoteTicketShard(connId, req->target_shard_id);
		}
		std::array<uint8_t, engine::network::kShardTicketHmacSize> hmac{};
		if (!ComputeTicketHmac(ticket_id.data(), ticket_id.size(), *accountOpt, req->target_shard_id, expires_at, character_id,
			m_secret, hmac.data(), hmac.size()))
		{
			LOG_ERROR(Core, "[ShardTicketHandler] ComputeTicketHmac failed (connId={})", connId);
			auto pkt = BuildErrorPacket(NetErrorCode::INTERNAL_ERROR, "ticket creation failed", requestId, sessionIdHeader);
			if (!pkt.empty())
				m_server->Send(connId, pkt);
			return;
		}
		auto ticketPayload = BuildShardTicketPayload(ticket_id, *accountOpt, req->target_shard_id, expires_at, character_id, hmac.data(), hmac.size());
		if (ticketPayload.empty())
		{
			LOG_ERROR(Core, "[ShardTicketHandler] BuildShardTicketPayload failed (connId={})", connId);
			auto pkt = BuildErrorPacket(NetErrorCode::INTERNAL_ERROR, "ticket creation failed", requestId, sessionIdHeader);
			if (!pkt.empty())
				m_server->Send(connId, pkt);
			return;
		}
		auto pkt = BuildShardTicketResponsePacket(requestId, ticketPayload);
		if (pkt.empty() || !m_server->Send(connId, pkt))
		{
			LOG_ERROR(Core, "[ShardTicketHandler] Send SHARD_TICKET_RESPONSE failed (connId={})", connId);
			return;
		}
		LOG_INFO(Core, "[ShardTicketHandler] Ticket issued (connId={} account_id={} target_shard_id={} expires_at={})",
			connId, *accountOpt, req->target_shard_id, expires_at);
	}
}
