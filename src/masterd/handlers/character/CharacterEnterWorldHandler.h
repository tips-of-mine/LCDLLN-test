#pragma once

#include <functional>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine::server::db
{
	class ConnectionPool;
}

namespace engine::server
{
	class NetServer;
	class SessionManager;
	class ConnectionSessionMap;
	class SessionCharacterMap;
	class ShardRegistry;
	class ShardTransferRegistry;
	class AnniversaryService;

	/// Phase 4 chat — Master-side handler for kOpcodeCharacterEnterWorldRequest.
	///
	/// Validates that the client's claimed character_id + character_name actually belong
	/// to the authenticated account (DB lookup gated by account_id), then registers the
	/// binding in \ref SessionCharacterMap so subsequent CHAT_SEND_REQUEST can :
	///   - use the character display name as sender (instead of the account login).
	///   - resolve /whisper targets by character name → connId.
	///
	/// TA.3 — Émet aussi un push `kOpcodeMasterToShardAdmitCharacter` au shard sur lequel
	/// vit le perso (résolu via `characters.server_id` + `ShardRegistry::GetShardConnection`)
	/// pour qu'il admette `(account_id, character_id)` dans son `AdmittedCharacterRegistry`.
	/// Sans ce push, le Hello UDP du client serait rejeté (ticket émis avant EnterWorld =
	/// `character_id=0` côté shard).
	///
	/// Idempotent : the same client may resend if it changes character (logout to
	/// CharacterSelect then re-EnterWorld).
	class CharacterEnterWorldHandler
	{
	public:
		void SetServer(NetServer* server);
		void SetSessionManager(SessionManager* sessions);
		void SetConnectionSessionMap(ConnectionSessionMap* map);
		void SetSessionCharacterMap(SessionCharacterMap* charMap);
		void SetConnectionPool(engine::server::db::ConnectionPool* pool);
		/// TA.3 — facultatif. Si non configuré, le push d'admission est skip (log WARN unique
		/// au premier EnterWorld). Permet de tourner sans cette fonctionnalité (tests / dev).
		void SetShardRegistry(ShardRegistry* registry);
		/// v1.0.146 — transferts entre shards en attente (EnterWorld ciblé).
		void SetTransferRegistry(ShardTransferRegistry* transfers) { m_transfers = transfers; }
		/// Lot 3.4 — présence : appelé à chaque EnterWorld réussi (transferts compris)
		/// avec le personnage, son compte, son nom et le shard qui l'héberge.
		using PresenceCallback = std::function<void(uint64_t characterId, uint64_t accountId,
			const std::string& name, uint32_t shardId)>;
		void SetPresenceCallback(PresenceCallback cb) { m_presence = std::move(cb); }

		/// Anniversaires (spec 2026-07-18) — facultatif. Si configuré, chaque
		/// EnterWorld validé passe par AnniversaryService::OnEnterWorld
		/// (exploits fidélité/naissance + courrier cadeau le jour J) et les
		/// déblocages sont notifiés au client par un ChatRelay « système ».
		void SetAnniversaryService(AnniversaryService* service);

		/// ETAPE5.3 — facultatif : tant que \p blocked renvoie vrai (arrêt ordonné du cluster
		/// en cours), toute entrée en jeu est refusée (réponse « refusé »).
		void SetAdmissionBlockedProvider(std::function<bool()> blocked) { m_admissionBlocked = std::move(blocked); }

		/// ADM.9 — facultatif : refus d'entrée en jeu par compte (serveur fermé par
		/// « /closed on » : seul le personnel entre). Vrai = refusé.
		void SetAccountAdmissionGate(std::function<bool(uint64_t accountId)> refused) { m_accountGate = std::move(refused); }

		/// ADM.9 — facultatif : appelé après chaque entrée en jeu validée (message du jour).
		void SetEnteredWorldCallback(std::function<void(uint32_t connId, uint64_t accountId)> cb) { m_enteredWorld = std::move(cb); }

		void HandlePacket(uint32_t connId, uint16_t opcode, uint32_t requestId, uint64_t sessionIdHeader,
			const uint8_t* payload, size_t payloadSize);

	private:
		NetServer*                          m_server   = nullptr;
		SessionManager*                     m_sessions = nullptr;
		ConnectionSessionMap*               m_connMap  = nullptr;
		SessionCharacterMap*                m_charMap  = nullptr;
		engine::server::db::ConnectionPool* m_pool     = nullptr;
		ShardRegistry*                      m_shardRegistry = nullptr; ///< TA.3 — lookup connId pour push d'admission.
		ShardTransferRegistry*              m_transfers = nullptr;     ///< v1.0.146 — EnterWorld ciblé.
		PresenceCallback                    m_presence;                ///< Lot 3.4 — groupes.
		AnniversaryService*                 m_anniversary = nullptr;   ///< Anniversaires — facultatif (nullptr = off).
		std::function<bool()>               m_admissionBlocked;        ///< ETAPE5.3 — arrêt ordonné en cours.
		std::function<bool(uint64_t)>       m_accountGate;             ///< ADM.9 — serveur fermé (/closed).
		std::function<void(uint32_t, uint64_t)> m_enteredWorld;        ///< ADM.9 — message du jour.
	};
}
