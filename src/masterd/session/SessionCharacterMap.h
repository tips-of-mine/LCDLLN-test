#pragma once

#include "src/masterd/account/AccountRole.h"

#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace engine::server
{
	/// Phase 4 chat — Maps a master TCP connection to the character the user is currently
	/// playing (declared by the client via kOpcodeCharacterEnterWorldRequest after EnterWorld).
	///
	/// Used by ChatRelayHandler for :
	///  - sender display in CHAT_RELAY (preferred over the AccountStore login).
	///  - whisper target resolution (lookup connId by normalized character name).
	///
	/// Thread-safe. Snapshot/Find helpers copy under the mutex.
	class SessionCharacterMap
	{
	public:
		struct CharacterInfo
		{
			uint64_t    accountId = 0;        ///< Compte propriétaire (pour la présence "en jeu" exposée au web-portal).
			uint64_t    characterId = 0;
			std::string characterName;        ///< Original UTF-8, displayed as-is.
			std::string normalizedName;       ///< Lowercased ASCII for whisper target match.
			AccountRole role = AccountRole::Player; ///< Rôle du compte (pour la ventilation /status par rôle).
			uint32_t    shardId = 0;          ///< ETAPE5.1 : shard qui héberge le personnage (characters.server_id), 0 = inconnu.
		};

		/// ETAPE5.1 — Liaison retirée par \ref TakeByShard (connexion à prévenir).
		struct ShardBinding
		{
			uint32_t connId = 0;
			uint64_t accountId = 0;
			uint64_t characterId = 0;
		};

		/// Ventilation du nombre de joueurs en jeu par rôle de compte. La somme des
		/// quatre champs vaut \ref Count() (un rôle Console — sentinel runtime non
		/// persisté — est compté comme \c player, cf. \ref CountByRole).
		struct RoleCounts
		{
			size_t player = 0;
			size_t moderator = 0;
			size_t game_master = 0;
			size_t administrator = 0;
		};

		/// Register or update the active character for \a connId.
		/// Removes any previous binding for the same connId and any name → conn binding
		/// that pointed at the old name (consistency under updates).
		/// \param accountId compte propriétaire (présence "en jeu" exposée au web-portal).
		/// \param shardId ETAPE5.1 : shard qui héberge le personnage (0 = inconnu, jamais
		///        concerné par \ref TakeByShard).
		void Set(uint32_t connId, uint64_t accountId, uint64_t characterId, std::string characterName,
			std::string normalizedName, AccountRole role, uint32_t shardId = 0);

		/// ETAPE5.1 — Retire toutes les liaisons dont le personnage est hébergé par
		/// \p shardId (shard déclaré mort) et les renvoie : ces personnages ne sont plus
		/// « en jeu » (présence, chat, /status) et l'appelant prévient chaque connexion.
		/// \p shardId == 0 ne retire rien.
		std::vector<ShardBinding> TakeByShard(uint32_t shardId);

		/// ETAPE5.1 — Mémorise le shard pour lequel \p connId vient d'obtenir un ticket
		/// (ShardTicketHandler, `target_shard_id` validé contre le registre). C'est le shard
		/// réellement rejoint ; si un personnage est déjà lié à cette connexion, son shard
		/// est mis à jour. Effacé par \ref Remove.
		void NoteTicketShard(uint32_t connId, uint32_t shardId);

		/// ETAPE5.1 — Shard du dernier ticket délivré à \p connId (nullopt si aucun).
		std::optional<uint32_t> TicketShard(uint32_t connId) const;

		/// v1.0.146 — connexion où le personnage \p characterId est en jeu (nullopt sinon).
		std::optional<uint32_t> FindConnByCharacterId(uint64_t characterId) const;

		/// Drop the binding for \a connId (call on connection close).
		void Remove(uint32_t connId);

		/// Snapshot of the character info for \a connId, or nullopt if not registered.
		std::optional<CharacterInfo> GetByConnId(uint32_t connId) const;

		/// Resolve a whisper target by normalized name → connId. Nullopt if not online.
		std::optional<uint32_t> FindConnByNormalizedName(const std::string& normalizedName) const;

		/// Nombre de joueurs ayant valide EnterWorld (connId actuellement en jeu).
		/// Utilise par l'API /status pour le compteur totalPlayers / per-shard players.
		size_t Count() const;

		/// Liste dédupliquée des accountId actuellement en jeu (post-EnterWorld).
		/// Utilisée par l'API HTTP /online-accounts (champ "inWorld") consommée par le
		/// web-portal pour la pastille "en jeu". L'ordre n'est pas garanti. Un compte
		/// n'apparaît qu'une fois même s'il avait (théoriquement) plusieurs connId.
		std::vector<uint64_t> ListInWorldAccountIds() const;

		/// Snapshot accountId → nom de personnage en jeu, pour la présence enrichie
		/// (/online-accounts). Si un compte a (théoriquement) plusieurs connId, l'un
		/// d'eux gagne arbitrairement. Comptes sans accountId (0) omis.
		std::unordered_map<uint64_t, std::string> SnapshotAccountIdToCharacterName() const;

		/// Ventilation de \ref Count() par rôle de compte. Utilisé par l'API /status
		/// pour les sous-compteurs players_by_role.
		RoleCounts CountByRole() const;

		/// Lowercase ASCII normalization (anything outside 0x00–0x7F is left untouched ;
		/// case folding restricted to 'A'–'Z'). Whisper lookup uses byte-equality on the
		/// normalized form, so non-ASCII names match exactly (no case-insensitive match
		/// for accentuated characters in v1).
		static std::string Normalize(const std::string& name);

	private:
		mutable std::mutex m_mutex;
		std::unordered_map<uint32_t, CharacterInfo>   m_byConn;
		std::unordered_map<std::string, uint32_t>     m_byNormalizedName;
		std::unordered_map<uint32_t, uint32_t>        m_ticketShardByConn; ///< ETAPE5.1 : connId → shard du dernier ticket
	};
}
