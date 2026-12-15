#include "src/masterd/handlers/chat/ChatRelayHandler.h"
#include "src/masterd/chat/ChatChannelRouting.h"

#include "src/shared/core/Log.h"
#include "src/shared/net/ChatSystem.h"
#include "src/shared/network/ChatPayloads.h"
#include "src/shared/network/ErrorPacket.h"
#include "src/shared/network/ProtocolV1Constants.h"
#include "src/masterd/account/AccountStore.h"
#include "src/masterd/account/AccountRecord.h"
#include "src/masterd/session/ConnectionSessionMap.h"
#include "src/shared/network/NetServer.h"
#include "src/masterd/session/SessionCharacterMap.h"
#include "src/masterd/session/SessionManager.h"
#include "src/masterd/social/IgnoreList.h"
#include "src/shared/db/ConnectionPool.h"
#include "src/shared/db/DbHelpers.h"
#include "src/shared/db/SqlPreparedStatement.h"

#include <mysql.h>

#include <chrono>
#include <cstdio>
#include <unordered_set>
#include <string>

namespace engine::server
{
	namespace
	{
		uint64_t NowUnixMsUtc()
		{
			using namespace std::chrono;
			return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
		}

		bool IsValidChannelByte(uint8_t channel)
		{
			// Aligné sur engine::net::ChatChannel : Say(0)..Friends(9). Tout au-delà rejeté.
			return channel <= static_cast<uint8_t>(engine::net::ChatChannel::Friends);
		}
	}

	void ChatRelayHandler::SetServer(NetServer* server)                       { m_server = server; }
	void ChatRelayHandler::SetSessionManager(SessionManager* sessions)        { m_sessions = sessions; }
	void ChatRelayHandler::SetConnectionSessionMap(ConnectionSessionMap* map) { m_connMap = map; }
	void ChatRelayHandler::SetSessionCharacterMap(SessionCharacterMap* charMap) { m_charMap = charMap; }
	void ChatRelayHandler::SetAccountStore(AccountStore* accounts)            { m_accounts = accounts; }
	void ChatRelayHandler::SetConnectionPool(engine::server::db::ConnectionPool* pool) { m_pool = pool; }
	void ChatRelayHandler::SetSanitizerConfig(const chat::ChatSanitizerConfig& cfg) { m_sanitizerCfg = cfg; }

	void ChatRelayHandler::HandlePacket(uint32_t connId, uint16_t opcode, uint32_t requestId, uint64_t sessionIdHeader,
		const uint8_t* payload, size_t payloadSize)
	{
		using namespace engine::network;
		if (opcode != kOpcodeChatSendRequest || !m_server || !m_sessions || !m_connMap || !m_accounts)
			return;

		auto parsed = ParseChatSendRequestPayload(payload, payloadSize);
		if (!parsed)
		{
			auto pkt = BuildErrorPacket(NetErrorCode::BAD_REQUEST, "invalid chat payload", requestId, sessionIdHeader);
			if (!pkt.empty())
				m_server->Send(connId, pkt);
			return;
		}

		if (!IsValidChannelByte(parsed->channel))
		{
			auto pkt = BuildErrorPacket(NetErrorCode::BAD_REQUEST, "invalid channel", requestId, sessionIdHeader);
			if (!pkt.empty())
				m_server->Send(connId, pkt);
			return;
		}

		// ETAPE5.1 — Dire et Crier sont du chat de proximité, relayé par le shard
		// (le master ne connaît pas les positions et les diffusait à tout le monde).
		// Le canal Server est réservé aux annonces du serveur. Les deux sont refusés
		// avec une erreur explicite : un client à jour ne les envoie plus ici.
		// Exception : une commande (« /help », « /time »…) tapée sans préfixe de canal
		// arrive sur Dire ; elle est traitée par le ChatCommandRouter plus bas et n'est
		// jamais diffusée, on la laisse donc passer.
		const bool isSlashCommand = !parsed->text.empty() && parsed->text.front() == '/';
		switch (chat::RouteClientChatChannel(parsed->channel))
		{
		case chat::ChatChannelRoute::Shard:
		{
			if (isSlashCommand)
				break;
			LOG_INFO(Net, "[ChatRelayHandler] canal de proximite {} refuse : relaye par le shard (conn_id={})",
				parsed->channel, connId);
			auto pkt = BuildErrorPacket(NetErrorCode::BAD_REQUEST, "proximity chat is relayed by the shard",
				requestId, sessionIdHeader);
			if (!pkt.empty())
				m_server->Send(connId, pkt);
			return;
		}
		case chat::ChatChannelRoute::Forbidden:
		{
			LOG_WARN(Net, "[ChatRelayHandler] canal Server refuse depuis un client (conn_id={})", connId);
			auto pkt = BuildErrorPacket(NetErrorCode::BAD_REQUEST, "server channel is reserved",
				requestId, sessionIdHeader);
			if (!pkt.empty())
				m_server->Send(connId, pkt);
			return;
		}
		case chat::ChatChannelRoute::Master:
			break;
		}

		if (parsed->text.empty())
		{
			// Empty message : on ignore silencieusement (pas d'erreur, l'utilisateur a sans
			// doute juste pressé Entrée sans contenu).
			return;
		}

		// Phase 2 CMANGOS.01 — Sanitization avant tout routage : UTF-8 safe truncation
		// (jamais couper au milieu d'un codepoint), strip zero-width chars, hyperlinks
		// whitelist (item/quest/achievement/spell). Si rejet, on consume silencieusement
		// (équivalent à "Empty message" — pas d'erreur réseau pour ne pas leaker la
		// règle exacte au client). Le sanitizer remplace l'ancienne troncature brute
		// à kMaxChatTextBytes, qui pouvait couper en plein milieu d'un caractère UTF-8.
		{
			auto sanitized = chat::Sanitize(parsed->text, m_sanitizerCfg);
			if (!sanitized.accepted)
			{
				LOG_INFO(Net, "[ChatRelayHandler] sanitize rejected reason='{}' text_len={}",
					sanitized.rejectReason, parsed->text.size());
				return;
			}
			parsed->text = std::move(sanitized.text);
		}
		// Garde-fou supplémentaire : si jamais maxMessageBytes était trop laxiste pour
		// kMaxChatTextBytes (limite wire), on resize encore (UTF-8 safe par construction
		// puisque le sanitizer a déjà coupé sur frontière).
		if (parsed->text.size() > kMaxChatTextBytes)
		{
			parsed->text.resize(kMaxChatTextBytes);
		}

		auto connSessionId = m_connMap->GetSessionId(connId);
		if (!connSessionId || *connSessionId == 0 || sessionIdHeader == 0 || *connSessionId != sessionIdHeader)
		{
			auto pkt = BuildErrorPacket(NetErrorCode::INVALID_CREDENTIALS, "session required", requestId, sessionIdHeader);
			if (!pkt.empty())
				m_server->Send(connId, pkt);
			return;
		}
		auto accountId = m_sessions->GetAccountId(*connSessionId);
		if (!accountId)
		{
			auto pkt = BuildErrorPacket(NetErrorCode::INVALID_CREDENTIALS, "account missing", requestId, sessionIdHeader);
			if (!pkt.empty())
				m_server->Send(connId, pkt);
			return;
		}

		// Phase 2 CMANGOS.01 — ChatGate : check ban / mute (DB) / anti-flood (RAM)
		// avant tout routage. Banned : silencieux (court-circuit, pas d'info au client).
		// Muted : notice "Server" avec la raison (et l'expiration si non permanente).
		// Flooding : notice générique "Slow down".
		{
			const uint64_t nowMs = NowUnixMsUtc();
			const auto gateResult = m_gate.DecideAndRecord(*accountId, nowMs);
			switch (gateResult.decision)
			{
				case chat::ChatGateDecision::Banned:
					LOG_INFO(Net, "[ChatRelayHandler] gate banned account={} text_len={}",
						*accountId, parsed->text.size());
					return;
				case chat::ChatGateDecision::Muted:
				{
					std::string body = "Vous êtes réduit au silence";
					if (!gateResult.reason.empty())
						body += " (" + gateResult.reason + ")";
					if (gateResult.untilTsMs == 0)
						body += " : permanent.";
					else
						body += ".";
					auto notice = BuildChatRelayPacket(nowMs,
						static_cast<uint8_t>(engine::net::ChatChannel::Server),
						"system", body, sessionIdHeader);
					if (!notice.empty())
						m_server->Send(connId, notice);
					LOG_INFO(Net, "[ChatRelayHandler] gate muted account={} until={} reason='{}'",
						*accountId, gateResult.untilTsMs, gateResult.reason);
					return;
				}
				case chat::ChatGateDecision::Flooding:
				{
					auto notice = BuildChatRelayPacket(nowMs,
						static_cast<uint8_t>(engine::net::ChatChannel::Server),
						"system", "Doucement : trop de messages à la suite.", sessionIdHeader);
					if (!notice.empty())
						m_server->Send(connId, notice);
					LOG_INFO(Net, "[ChatRelayHandler] gate flooding account={}", *accountId);
					return;
				}
				case chat::ChatGateDecision::Allowed:
					break;
			}
		}

		// Phase 2 CMANGOS.01 sub-PR 2 — ChatCommandRouter : si le texte
		// commence par '/', on tente un dispatch avant le routage de canal.
		// Si Dispatched ou InsufficientRole/UnknownCommand, on consume le
		// message (pas de broadcast). Si NotACommand (pas un '/'), on
		// continue le flot normal. Si le router est vide (pas de commande
		// enregistrée), tout '/foo' devient UnknownCommand → on coupe la
		// chaîne avec une notice — politique conservative : ne pas
		// broadcaster un slash-command non géré.
		if (!parsed->text.empty() && parsed->text.front() == '/' && m_accounts)
		{
			std::string cmdName;
			const auto callerRole = m_accounts->GetRole(*accountId);
			const auto dispatch = m_commandRouter.Dispatch(parsed->text, *accountId,
				callerRole, &cmdName, connId, sessionIdHeader);
			switch (dispatch)
			{
				case chat::CommandDispatchResult::Dispatched:
					LOG_INFO(Net, "[ChatRelayHandler] cmd dispatched account={} cmd='/{}'",
						*accountId, cmdName);
					return;
				case chat::CommandDispatchResult::InsufficientRole:
				{
					const uint64_t ts0 = NowUnixMsUtc();
					auto notice = BuildChatRelayPacket(ts0,
						static_cast<uint8_t>(engine::net::ChatChannel::Server),
						"system", "Vous n'avez pas le rôle requis pour /" + cmdName + " (voir /help /" + cmdName + ").",
						sessionIdHeader);
					if (!notice.empty())
						m_server->Send(connId, notice);
					LOG_INFO(Net, "[ChatRelayHandler] cmd denied account={} cmd='/{}' role={}",
						*accountId, cmdName, static_cast<int>(callerRole));
					return;
				}
				case chat::CommandDispatchResult::UnknownCommand:
				{
					const uint64_t ts0 = NowUnixMsUtc();
					auto notice = BuildChatRelayPacket(ts0,
						static_cast<uint8_t>(engine::net::ChatChannel::Server),
						"system", "Commande inconnue : /" + cmdName + " — tapez /help pour la liste ou /search <mot>.",
						sessionIdHeader);
					if (!notice.empty())
						m_server->Send(connId, notice);
					return;
				}
				case chat::CommandDispatchResult::NotACommand:
					// Ne devrait pas arriver vu le check '/' au-dessus,
					// mais par sûreté : on continue le routage.
					break;
			}
		}

		// Phase 4 — Sender display name : preference au character_name (post-EnterWorld)
		// via SessionCharacterMap, fallback au login d'account si le client n'a pas encore
		// declaré son perso (ex. message envoyé entre EnterWorld et la confirmation du
		// CHARACTER_ENTER_WORLD_RESPONSE).
		std::string sender;
		if (m_charMap)
		{
			if (auto info = m_charMap->GetByConnId(connId))
				sender = info->characterName;
		}
		if (sender.empty())
		{
			auto accountRec = m_accounts->FindByAccountId(*accountId);
			if (!accountRec)
			{
				auto pkt = BuildErrorPacket(NetErrorCode::INTERNAL_ERROR, "account lookup failed", requestId, sessionIdHeader);
				if (!pkt.empty())
					m_server->Send(connId, pkt);
				return;
			}
			sender = accountRec->login;
		}

		// Phase 4 — Whisper : résolution du target par nom normalisé.
		if (parsed->channel == static_cast<uint8_t>(engine::net::ChatChannel::Whisper))
		{
			if (!m_charMap || parsed->targetToken.empty())
			{
				const uint64_t ts0 = NowUnixMsUtc();
				auto notice = BuildChatRelayPacket(ts0,
					static_cast<uint8_t>(engine::net::ChatChannel::Server),
					"system",
					"Précisez à qui chuchoter.",
					sessionIdHeader);
				if (!notice.empty())
					m_server->Send(connId, notice);
				return;
			}
			const std::string targetNorm = SessionCharacterMap::Normalize(parsed->targetToken);
			auto destConnOpt = m_charMap->FindConnByNormalizedName(targetNorm);
			if (!destConnOpt)
			{
				const uint64_t ts0 = NowUnixMsUtc();
				auto notice = BuildChatRelayPacket(ts0,
					static_cast<uint8_t>(engine::net::ChatChannel::Server),
					"system",
					"Le joueur « " + parsed->targetToken + " » n'est pas connecté.",
					sessionIdHeader);
				if (!notice.empty())
					m_server->Send(connId, notice);
				LOG_INFO(Net, "[ChatRelayHandler] Whisper from '{}' to '{}' : target offline",
					sender, parsed->targetToken);
				return;
			}
			const uint32_t destConn = *destConnOpt;
			const uint64_t ts = NowUnixMsUtc();

			// Pour le destinataire : on doit utiliser SON sessionId. On le récupère via
			// ConnectionSessionMap.
			auto destSessionOpt = m_connMap->GetSessionId(destConn);
			if (destSessionOpt)
			{
				// CMANGOS.25 (Phase 3.25 step 3+4) — IgnoreList filter : si le
				// destinataire a ignore l'expediteur, on drop silencieusement
				// l'envoi vers le destinataire. L'echo a l'expediteur est conserve
				// (le but du ticket : l'expediteur ne sait pas qu'il est ignore).
				bool dropForRecipient = false;
				if (m_ignoreMgr)
				{
					auto destAccountOpt = m_sessions->GetAccountId(*destSessionOpt);
					if (destAccountOpt && m_ignoreMgr->IsIgnored(*destAccountOpt, *accountId))
					{
						dropForRecipient = true;
						LOG_INFO(Net, "[ChatRelayHandler] Whisper drop for recipient (ignored) sender_acc={} dest_acc={}",
							*accountId, *destAccountOpt);
					}
				}
				if (!dropForRecipient)
				{
					// Texte vu par le destinataire : "[from sender] body" — pour qu'il sache de qui ca vient.
					const std::string toRecipient = "[from " + sender + "] " + parsed->text;
					auto pktDest = BuildChatRelayPacket(ts, parsed->channel, sender, toRecipient, *destSessionOpt);
					if (!pktDest.empty())
						m_server->Send(destConn, pktDest);
				}
			}

			// Echo expéditeur : "[to target] body" — confirmation que le whisper est bien parti.
			const std::string toSender = "[to " + parsed->targetToken + "] " + parsed->text;
			auto pktSender = BuildChatRelayPacket(ts, parsed->channel, sender, toSender, sessionIdHeader);
			if (!pktSender.empty())
				m_server->Send(connId, pktSender);

			LOG_INFO(Net, "[ChatRelayHandler] Whisper '{}' -> '{}' (text_len={})",
				sender, parsed->targetToken, parsed->text.size());
			return;
		}

		// Phase 5.1 — Guild routing : SQL `guild_members` (1) sender's guild, (2) co-members.
		if (parsed->channel == static_cast<uint8_t>(engine::net::ChatChannel::Guild))
		{
			if (!m_pool)
			{
				// Pas de pool DB attaché : fallback broadcast pour ne pas perdre le message.
				LOG_WARN(Net, "[ChatRelayHandler] Guild routing requested but no ConnectionPool ; falling back to broadcast");
			}
			else
			{
				auto guard = m_pool->Acquire();
				MYSQL* mysql = guard.get();
				auto* stmtCache = guard.cache();
				if (!mysql)
				{
					auto pkt = BuildErrorPacket(NetErrorCode::INTERNAL_ERROR, "database unavailable", requestId, sessionIdHeader);
					if (!pkt.empty())
						m_server->Send(connId, pkt);
					return;
				}

				// Une seule requête : récupère tous les player_id qui partagent la guilde du sender.
				// Si le sender n'a pas de ligne dans guild_members → result vide → on notice.
				// N1-B : prepared statement (bind accountId, utilisé dans la sub-query).
				std::unordered_set<uint64_t> memberAccountIds;
				if (!stmtCache)
				{
					LOG_WARN(Net, "[ChatRelayHandler] Guild routing : cache de prepared statements absent");
				}
				else
				{
					auto* stmt = stmtCache->Acquire(mysql,
						"SELECT player_id FROM guild_members WHERE guild_id = "
						"(SELECT guild_id FROM guild_members WHERE player_id = ? LIMIT 1)");
					if (stmt && stmt->Bind(0, *accountId) && stmt->Execute())
					{
						while (stmt->FetchRow())
						{
							const uint64_t pid = stmt->GetUInt64(0);
							if (pid != 0u)
								memberAccountIds.insert(pid);
						}
					}
				}

				if (memberAccountIds.empty())
				{
					// Sender pas dans une guilde (ou guilde vide — impossible normalement) → notice.
					const uint64_t ts0 = NowUnixMsUtc();
					auto notice = BuildChatRelayPacket(ts0,
						static_cast<uint8_t>(engine::net::ChatChannel::Server),
						"system",
						"Vous n'êtes dans aucune guilde.",
						sessionIdHeader);
					if (!notice.empty())
						m_server->Send(connId, notice);
					LOG_INFO(Net, "[ChatRelayHandler] Guild from '{}' rejected : not in a guild", sender);
					return;
				}

				// Snapshot connId↔sessionId → on filtre ceux dont l'account_id est dans le set.
				const uint64_t ts = NowUnixMsUtc();
				const auto snapshot = m_connMap->Snapshot();
				size_t delivered = 0;
				for (const auto& [destConn, destSession] : snapshot)
				{
					auto destAccountOpt = m_sessions->GetAccountId(destSession);
					if (!destAccountOpt)
						continue;
					if (memberAccountIds.find(*destAccountOpt) == memberAccountIds.end())
						continue;
					auto pkt = BuildChatRelayPacket(ts, parsed->channel, sender, parsed->text, destSession);
					if (pkt.empty())
						continue;
					if (m_server->Send(destConn, pkt))
						++delivered;
				}
				LOG_INFO(Net, "[ChatRelayHandler] Guild routing sender='{}' members_total={} delivered={}",
					sender, memberAccountIds.size(), delivered);
				return;
			}
		}

		// Phase 5.2 — Friends routing : SQL `friends` (status=1 accepted) → set d'account_id.
		// Le sender est ajouté au set pour qu'il voie son propre message echo (cohérent avec
		// le comportement guild où sender ∈ guild_members).
		if (parsed->channel == static_cast<uint8_t>(engine::net::ChatChannel::Friends))
		{
			if (!m_pool)
			{
				LOG_WARN(Net, "[ChatRelayHandler] Friends routing requested but no ConnectionPool ; falling back to broadcast");
			}
			else
			{
				auto guard = m_pool->Acquire();
				MYSQL* mysql = guard.get();
				auto* stmtCache = guard.cache();
				if (!mysql)
				{
					auto pkt = BuildErrorPacket(NetErrorCode::INTERNAL_ERROR, "database unavailable", requestId, sessionIdHeader);
					if (!pkt.empty())
						m_server->Send(connId, pkt);
					return;
				}

				// N1-B : prepared statement (bind accountId).
				std::unordered_set<uint64_t> friendAccountIds;
				friendAccountIds.insert(*accountId); // sender voit son propre echo
				if (!stmtCache)
				{
					LOG_WARN(Net, "[ChatRelayHandler] Friends routing : cache de prepared statements absent");
				}
				else
				{
					auto* stmt = stmtCache->Acquire(mysql,
						"SELECT friend_id FROM friends WHERE player_id = ? AND status = 1");
					if (stmt && stmt->Bind(0, *accountId) && stmt->Execute())
					{
						while (stmt->FetchRow())
						{
							const uint64_t fid = stmt->GetUInt64(0);
							if (fid != 0u)
								friendAccountIds.insert(fid);
						}
					}
				}

				if (friendAccountIds.size() == 1u)
				{
					// Aucune ligne friends → seul le sender est dans le set → notice "no friends online".
					// Distinct du cas "vraiment 0 amis" vs "amis tous offline" — pour MVP on ne discrimine pas.
					const uint64_t ts0 = NowUnixMsUtc();
					auto notice = BuildChatRelayPacket(ts0,
						static_cast<uint8_t>(engine::net::ChatChannel::Server),
						"system",
						"Aucun ami connecté pour recevoir votre message.",
						sessionIdHeader);
					if (!notice.empty())
						m_server->Send(connId, notice);
					LOG_INFO(Net, "[ChatRelayHandler] Friends from '{}' : no recipients (only self)", sender);
					return;
				}

				const uint64_t ts = NowUnixMsUtc();
				const auto snapshot = m_connMap->Snapshot();
				size_t delivered = 0;
				for (const auto& [destConn, destSession] : snapshot)
				{
					auto destAccountOpt = m_sessions->GetAccountId(destSession);
					if (!destAccountOpt)
						continue;
					if (friendAccountIds.find(*destAccountOpt) == friendAccountIds.end())
						continue;
					auto pkt = BuildChatRelayPacket(ts, parsed->channel, sender, parsed->text, destSession);
					if (pkt.empty())
						continue;
					if (m_server->Send(destConn, pkt))
						++delivered;
				}
				LOG_INFO(Net, "[ChatRelayHandler] Friends routing sender='{}' friends_total={} delivered={}",
					sender, friendAccountIds.size() - 1u, delivered);
				return;
			}
		}

		// Broadcast : un même paquet à toutes les sessions actives. Chaque destinataire reçoit
		// le packet avec SON propre sessionId dans l'en-tête (assemblage par paquet, pas un seul
		// PacketBuilder réutilisé) — sinon le client filtrerait éventuellement par session.
		const uint64_t ts = NowUnixMsUtc();
		const auto snapshot = m_connMap->Snapshot();
		size_t delivered = 0;
		size_t droppedByIgnore = 0;
		for (const auto& [destConn, destSession] : snapshot)
		{
			// CMANGOS.25 (Phase 3.25 step 3+4) — IgnoreList filter : skip
			// destinataires qui ont ignore l'expediteur. Le sender ne s'ignore
			// pas lui-meme (verifie cote IgnoreListManager::Ignore via SelfIgnore),
			// donc l'echo personnel passe toujours.
			if (m_ignoreMgr)
			{
				auto destAccountOpt = m_sessions->GetAccountId(destSession);
				if (destAccountOpt && m_ignoreMgr->IsIgnored(*destAccountOpt, *accountId))
				{
					++droppedByIgnore;
					continue;
				}
			}
			auto pkt = BuildChatRelayPacket(ts, parsed->channel, sender, parsed->text, destSession);
			if (pkt.empty())
				continue;
			if (m_server->Send(destConn, pkt))
				++delivered;
		}
		// Log INCLUT le texte du message pour audit/moderation (demande utilisateur).
		// Tronque a 200 chars dans le log pour ne pas saturer le subsystem si un
		// joueur poste un pave ; le payload reseau passe entier (jusqu'a kProtocolV1MaxStringLength).
		std::string textForLog = parsed->text;
		if (textForLog.size() > 200u)
		{
			textForLog.resize(200u);
			textForLog += "...[truncated]";
		}
		LOG_INFO(Net, "[ChatRelayHandler] Chat broadcast sender='{}' channel={} text_len={} delivered={}/{} dropped_ignore={} text='{}'",
			sender, static_cast<unsigned>(parsed->channel), parsed->text.size(), delivered, snapshot.size(), droppedByIgnore, textForLog);
	}
}
