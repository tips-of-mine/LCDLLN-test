#pragma once

#include "src/shared/network/ProtocolV1Constants.h"
#include "src/shared/network/ServerMeta.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace engine::network
{
	/// Parsed SHARD_REGISTER payload: name, endpoint, max_capacity, current_load,
	/// build_version, plus présentation publique (display_name + game_mode + ruleset).
	struct ShardRegisterPayload
	{
		std::string name;            ///< Identifiant technique unique (clé de dédup à la reconnexion).
		std::string endpoint;
		std::string udp_endpoint;    ///< TB.1: endpoint UDP gameplay du shard (host:port). Vide si non annoncé.
		uint32_t max_capacity = 0;
		uint32_t current_load = 0;
		std::string build_version;
		std::string display_name;    ///< Nom public affiché au joueur (ne PAS confondre avec name).
		ShardGameMode game_mode = ShardGameMode::PvE;
		ShardRuleset ruleset = ShardRuleset::Cooperative;
		std::string region;          ///< Région annoncée (texte libre, ex. « eu-west »), exposée par l'API /status.
		/// v1.0.146 — rôle du shard (octet ADDITIF en queue ; absent = World). Un shard
		/// d'instances n'apparaît pas dans SERVER_LIST : on n'y entre que par transfert.
		ShardRole role = ShardRole::World;
	};

	/// Parses SHARD_REGISTER payload. Returns nullopt if truncated or invalid.
	std::optional<ShardRegisterPayload> ParseShardRegisterPayload(const uint8_t* payload, size_t payloadSize);

	/// Builds SHARD_REGISTER payload (Shard→Master). TB.1: \a udp_endpoint annonce l'endpoint
	/// UDP gameplay du shard (relayé au client via SERVER_LIST).
	std::vector<uint8_t> BuildShardRegisterPayload(std::string_view name, std::string_view endpoint,
		std::string_view udp_endpoint, uint32_t max_capacity, uint32_t current_load, std::string_view build_version,
		std::string_view display_name = {}, ShardGameMode game_mode = ShardGameMode::PvE,
		ShardRuleset ruleset = ShardRuleset::Cooperative, std::string_view region = {}, ShardRole role = ShardRole::World);

	/// Parsed SHARD_REGISTER_OK payload: shard_id.
	struct ShardRegisterOkPayload
	{
		uint32_t shard_id = 0;
	};
	std::optional<ShardRegisterOkPayload> ParseShardRegisterOkPayload(const uint8_t* payload, size_t payloadSize);

	/// Builds SHARD_REGISTER_OK packet (Master→Shard). requestId from register request.
	std::vector<uint8_t> BuildShardRegisterOkPacket(uint32_t shard_id, uint32_t requestId);

	/// Error code for SHARD_REGISTER_ERROR (internal, not NetErrorCode).
	enum class ShardRegisterErrorCode : uint32_t
	{
		DuplicateName = 1,
		InvalidPayload = 2,
	};

	/// Builds SHARD_REGISTER_ERROR packet (Master→Shard).
	std::vector<uint8_t> BuildShardRegisterErrorPacket(ShardRegisterErrorCode code, uint32_t requestId);

	/// Présence d'un joueur en jeu remontée par le shard dans le heartbeat enrichi
	/// (protocole v9). Alimente la présence enrichie exposée au web-portal.
	struct ShardPlayerPresence
	{
		uint64_t accountId = 0;
		uint64_t characterId = 0;
		uint32_t level = 0;
		uint32_t zoneId = 0;
	};

	/// Parsed SHARD_HEARTBEAT payload: shard_id, current_load, timestamp (M22.3).
	/// v9 : `players` est rempli si le payload contient le tableau optionnel en queue
	/// (vide pour un heartbeat legacy sans joueurs).
	struct ShardHeartbeatPayload
	{
		uint32_t shard_id = 0;
		uint32_t current_load = 0;
		uint64_t timestamp = 0;
		std::vector<ShardPlayerPresence> players;
		/// ETAPE5.4 — contre-pression (queue optionnelle après le tableau de joueurs ;
		/// absente d'un shard antérieur : hasBackPressure = false).
		bool hasBackPressure = false;
		bool saturated = false;          ///< le shard refuse de nouveaux joueurs (délestage, file pleine)
		uint16_t tickLoadPercent = 0;    ///< charge lissée du tick, % du budget (0..1000)
	};
	std::optional<ShardHeartbeatPayload> ParseShardHeartbeatPayload(const uint8_t* payload, size_t payloadSize);

	/// ETAPE5.4 — contre-pression remontée par le shard dans son heartbeat.
	/// Encodage : après le tableau de joueurs (toujours présent, éventuellement vide),
	/// u8 version (1), u8 longueur des champs (3), u8 drapeaux (bit 0 = saturé), u16
	/// charge du tick en %. Un master antérieur ignore ces octets de queue ; une version
	/// future peut allonger les champs (la longueur permet de les sauter).
	struct ShardBackPressure
	{
		bool saturated = false;
		uint16_t tickLoadPercent = 0;
	};

	/// Builds SHARD_HEARTBEAT payload (Shard→Master). timestamp: e.g. seconds since epoch or monotonic.
	/// \param players liste optionnelle des joueurs en jeu (présence enrichie v9). Vide = heartbeat legacy.
	/// \param backPressure ETAPE5.4 : contre-pression à joindre (nullptr = heartbeat v9 inchangé).
	std::vector<uint8_t> BuildShardHeartbeatPayload(uint32_t shard_id, uint32_t current_load, uint64_t timestamp = 0,
		const std::vector<ShardPlayerPresence>& players = {}, const ShardBackPressure* backPressure = nullptr);

	/// Parsed MASTER_TO_SHARD_ADMIT_CHARACTER payload : (account_id, character_id, character_name, gender).
	/// Émis par le master (CharacterEnterWorldHandler) à destination du shard via la
	/// connexion TCP persistante établie par ShardToMasterClient. Le shard l'utilise pour
	/// admettre (account_id, character_id) dans son AdmittedCharacterRegistry → le Hello
	/// UDP du client (clientNonce=character_id) sera ensuite accepté. TD.5 — `character_name`
	/// vient de la table SQL `characters.name` et permet au shard (en mode no-DB en
	/// particulier) de remplir `ConnectedClient.characterName`, donc la plaque de nom
	/// des avatars distants côté client. TD.6 — `gender` vient de `characters.gender`
	/// (migration 0067, "male"/"female") et permet au client de choisir le mesh skinné
	/// correct pour les avatars distants.
	struct AdmitCharacterPayload
	{
		uint64_t account_id = 0;
		uint64_t character_id = 0;
		std::string character_name;
		std::string gender;
		/// Roadmap-7 (2026-07-19) — guilde du compte (table guild_members_v2 côté
		/// master, un compte = au plus une guilde). 0 = sans guilde OU master
		/// antérieur à cette extension (champ optionnel en queue, cf. Parse).
		/// Permet au shard (y compris no-DB) de connaître l'appartenance de
		/// guilde des joueurs connectés (ex. partage du buff gâteau, dette #991).
		uint64_t guild_id = 0;
		/// ETAPE1.2 — génération du verrou de propriété attribué par le master à
		/// l'admission (characters.owner_generation, migration 0077). Le shard la
		/// présente à chaque sauvegarde : une écriture n'est acceptée que si la
		/// génération en base est toujours la sienne (« un seul propriétaire »).
		/// 0 = master antérieur à l'extension (champ optionnel en queue, cf. Parse).
		uint64_t owner_generation = 0;
		/// ETAPE3.1 — clé de session UDP tirée par le client à l'EnterWorld et relayée
		/// par le master (canal TLS). Le shard en dérive la clé de chiffrement des
		/// datagrammes de jeu de ce personnage (cf. UdpSecureChannel.h). Champ
		/// optionnel en queue, après owner_generation : absent = master ou client
		/// antérieur, session non chiffrable.
		bool has_udp_session_key = false;
		std::array<uint8_t, 32> udp_session_key{};
	};

	/// Parses MASTER_TO_SHARD_ADMIT_CHARACTER payload. Returns nullopt if truncated.
	std::optional<AdmitCharacterPayload> ParseAdmitCharacterPayload(const uint8_t* payload, size_t payloadSize);

	/// Builds MASTER_TO_SHARD_ADMIT_CHARACTER packet (Master→Shard, push, request_id=0).
	/// \param character_name nom du personnage (table SQL characters.name) ; sera tronqué
	///        à 32 caractères côté master avant l'appel (cohérent avec la contrainte SQL).
	/// \param gender genre du personnage ("male"/"female", cf. migration 0067).
	/// \param guild_id Roadmap-7 — guilde du compte (0 = sans guilde). Champ ADDITIF en
	///        queue de payload : un shard ancien l'ignore, un master ancien ne l'émet pas.
	/// \param owner_generation ETAPE1.2 — génération du verrou de propriété attribuée
	///        à cette admission (0 = pas de verrou). Champ ADDITIF après guild_id.
	/// \param udp_session_key ETAPE3.1 — clé de session UDP du client (32 octets), champ
	///        ADDITIF après owner_generation ; nullptr = pas de clé (rien n'est écrit).
	std::vector<uint8_t> BuildAdmitCharacterPacket(uint64_t account_id, uint64_t character_id,
		std::string_view character_name, std::string_view gender, uint64_t guild_id = 0,
		uint64_t owner_generation = 0, const std::array<uint8_t, 32>* udp_session_key = nullptr);

	/// ETAPE5.1 — raison d'une notification de perte de shard (kOpcodeShardLostNotification).
	enum class ShardLostReason : uint8_t
	{
		HeartbeatTimeout = 1, ///< le shard ne donne plus signe de vie (heartbeat expiré)
		Shutdown = 2,         ///< arrêt ordonné du shard (réservé, ETAPE5.3)
	};

	/// ETAPE5.1 — payload de kOpcodeShardLostNotification (Master → Client, push).
	struct ShardLostNotificationPayload
	{
		uint32_t shardId = 0;
		ShardLostReason reason = ShardLostReason::HeartbeatTimeout;
	};

	/// Construit le paquet complet (en-tête + payload, request_id = 0).
	/// \param sessionId en-tête de session du destinataire (0 accepté).
	std::vector<uint8_t> BuildShardLostNotificationPacket(uint32_t shardId, ShardLostReason reason, uint64_t sessionId = 0);

	/// Décode le payload ; nullopt si tronqué. Une raison inconnue est conservée telle quelle
	/// (rétro-compatibilité : le client traite toute raison comme une perte).
	std::optional<ShardLostNotificationPayload> ParseShardLostNotificationPayload(const uint8_t* payload, size_t payloadSize);

	/// ETAPE5.3 — ordre d'arrêt ordonné envoyé par le master au shard (kOpcodeMasterToShardShutdown).
	/// \param reason motif lisible (journalisé par le shard), tronqué à 200 octets.
	std::vector<uint8_t> BuildMasterToShardShutdownPacket(std::string_view reason);

	/// Décode le motif de kOpcodeMasterToShardShutdown ; nullopt si le payload est invalide.
	std::optional<std::string> ParseMasterToShardShutdownPayload(const uint8_t* payload, size_t payloadSize);

	/// ETAPE5.6 — demande de prélèvement d'or pour un courrier (kOpcodeMasterToShardMailDebit).
	struct MailDebitPayload
	{
		std::string operationId; ///< mail-<mailId> (idempotent)
		uint64_t characterId = 0;
		uint64_t gold = 0;
	};
	std::vector<uint8_t> BuildMailDebitPacket(const MailDebitPayload& p);
	std::optional<MailDebitPayload> ParseMailDebitPayload(const uint8_t* payload, size_t payloadSize);

	/// ETAPE5.6 — réponse du shard (kOpcodeShardToMasterMailDebitResult) ; \p result =
	/// engine::mail::MailDebitResult.
	struct MailDebitResultPayload
	{
		std::string operationId;
		uint8_t result = 0;
	};
	std::vector<uint8_t> BuildMailDebitResultPacket(const MailDebitResultPayload& p);
	std::optional<MailDebitResultPayload> ParseMailDebitResultPayload(const uint8_t* payload, size_t payloadSize);

	/// ETAPE5.6 — « courrier à créditer » pour \p characterId (kOpcodeMasterToShardMailboxPoke).
	std::vector<uint8_t> BuildMailboxPokePacket(uint64_t characterId);
	std::optional<uint64_t> ParseMailboxPokePayload(const uint8_t* payload, size_t payloadSize);

	// =====================================================================
	// ADM.0 — commandes de jeu (MJ) relayées du master au shard de l'acteur.
	// Le master vérifie le rôle (slash_commands.json) puis envoie 216 au shard qui
	// héberge le personnage de l'appelant ; le shard exécute au tick et répond 217
	// (lignes de texte renvoyées dans le chat de l'appelant).
	// =====================================================================

	/// Statut d'exécution d'une commande relayée (kOpcodeShardToMasterGmCommandResult).
	enum class GmCommandStatus : uint8_t
	{
		Ok = 0,          ///< exécutée.
		Usage = 1,       ///< arguments invalides (les lignes donnent la syntaxe).
		NotFound = 2,    ///< cible introuvable (joueur hors ligne, lieu, objet…).
		Denied = 3,      ///< rôle insuffisant (double contrôle du shard) ou cible protégée.
		Unknown = 4,     ///< commande inconnue de ce shard (binaire plus ancien que le master).
		Unavailable = 5, ///< fonction indisponible (base absente, système non chargé…).
		Failed = 6,      ///< erreur pendant l'exécution.
	};

	/// Bornes du wire (le paquet complet reste sous kProtocolV1MaxPacketSize).
	inline constexpr size_t kGmCommandMaxNameBytes = 32u;
	inline constexpr size_t kGmCommandMaxArgsBytes = 512u;
	inline constexpr size_t kGmCommandMaxActorNameBytes = 64u;
	inline constexpr size_t kGmCommandMaxLines = 48u;
	inline constexpr size_t kGmCommandMaxLineBytes = 300u;
	inline constexpr size_t kGmCommandMaxResultBytes = 14000u;

	/// ADM.0 — demande d'exécution (kOpcodeMasterToShardGmCommand).
	struct GmCommandRequestPayload
	{
		uint64_t requestId = 0;         ///< attribué par le master (corrélation de la réponse).
		uint64_t actorAccountId = 0;    ///< compte qui a tapé la commande (réponse, audit).
		uint64_t actorCharacterId = 0;  ///< personnage sur lequel la commande agit par défaut.
		uint8_t actorRole = 0;          ///< engine::server::AccountRole de l'appelant.
		std::string actorName;          ///< nom affiché de l'appelant (messages aux cibles).
		std::string command;            ///< nom canonique, minuscules, sans « / » (ex. « tp »).
		std::string args;               ///< texte après la commande.
	};
	std::vector<uint8_t> BuildMasterToShardGmCommandPacket(const GmCommandRequestPayload& p);
	std::optional<GmCommandRequestPayload> ParseGmCommandRequestPayload(const uint8_t* payload, size_t payloadSize);

	/// ADM.0 — résultat (kOpcodeShardToMasterGmCommandResult).
	struct GmCommandResultPayload
	{
		uint64_t requestId = 0;
		uint64_t actorAccountId = 0;
		uint8_t status = 0;             ///< GmCommandStatus.
		std::vector<std::string> lines; ///< texte à afficher à l'appelant (≤ kGmCommandMaxLines).
	};
	/// Les lignes au-delà des bornes (nombre, taille unitaire, total) sont tronquées ;
	/// une dernière ligne « … (réponse tronquée) » le signale.
	std::vector<uint8_t> BuildShardToMasterGmCommandResultPacket(const GmCommandResultPayload& p);
	std::optional<GmCommandResultPayload> ParseGmCommandResultPayload(const uint8_t* payload, size_t payloadSize);

	// =====================================================================
	// v1.0.146 — transfert d'un personnage entre shards (cartes instanciées).
	// =====================================================================

	/// Sens d'un transfert.
	enum class InstanceTransferDirection : uint8_t
	{
		ToInstance = 1, ///< shard du monde → shard d'instances (porte `to_instance`)
		Return = 2,     ///< shard d'instances → shard d'origine (sortie, renvoi, exemplaire mort)
		Rejoin = 3,     ///< master → shard d'instances : retour à la reconnexion (I3 a) si l'exemplaire vit
	};

	/// Charge utile de kOpcodeShardToMasterInstanceTransfer (demande) et de
	/// kOpcodeMasterToShardInstanceArrival (même contenu, relayé au shard d'arrivée).
	/// Positions en mètres (flottants IEEE 754 transmis bit à bit).
	struct InstanceTransferPayload
	{
		InstanceTransferDirection direction = InstanceTransferDirection::ToInstance;
		uint64_t accountId = 0;
		uint64_t characterId = 0;
		uint32_t sourceShardId = 0;   ///< shard qui demande (rempli par le master au relais)
		uint32_t targetShardId = 0;   ///< 0 à la demande ToInstance : le master choisit le shard d'instances
		std::string templateId;       ///< modèle d'exemplaire (ToInstance), vide pour Return
		uint64_t groupKey = 0;        ///< clé d'exemplaire (InstanceDirectory::KeyFor…)
		uint8_t returnMap = 0;        ///< engine::world::cells::CellMap du point de retour
		float returnX = 0.0f, returnY = 0.0f, returnZ = 0.0f; ///< point de retour devant la porte
	};
	std::vector<uint8_t> BuildInstanceTransferPacket(uint16_t opcode, const InstanceTransferPayload& p);
	/// \return nullopt si tronqué, sens inconnu, identifiants nuls ou position non finie.
	std::optional<InstanceTransferPayload> ParseInstanceTransferPayload(const uint8_t* payload, size_t payloadSize);

	/// Motif d'un changement de shard annoncé au client.
	enum class ShardTransferReason : uint8_t
	{
		EnterInstance = 1, ///< entrée dans un exemplaire
		LeaveInstance = 2, ///< retour devant la porte
	};

	/// kOpcodeShardTransferNotification (Master → Client, push) : le client refait son
	/// EnterWorld avec \p targetShardId puis rejoint \p udpEndpoint (host:port).
	struct ShardTransferNotificationPayload
	{
		uint32_t targetShardId = 0;
		std::string udpEndpoint;
		ShardTransferReason reason = ShardTransferReason::EnterInstance;
	};
	std::vector<uint8_t> BuildShardTransferNotificationPacket(const ShardTransferNotificationPayload& p, uint64_t sessionId = 0);
	/// \return nullopt si tronqué, shard nul ou point de terminaison vide.
	std::optional<ShardTransferNotificationPayload> ParseShardTransferNotificationPayload(const uint8_t* payload, size_t payloadSize);

	// =====================================================================
	// Lot 3.4 — groupes tenus par le master.
	// =====================================================================

	/// Commande de groupe transmise par un shard (action d'un joueur).
	enum class GroupCommandOp : uint8_t
	{
		Invite = 1,      ///< inviter targetName
		Accept = 2,      ///< accepter l'invitation en attente
		Decline = 3,     ///< refuser l'invitation en attente
		Kick = 4,        ///< exclure targetName (chef seulement)
		Leave = 5,       ///< quitter le groupe
		SetLootMode = 6, ///< changer le mode de butin (chef seulement)
	};

	/// kOpcodeShardToMasterGroupCommand.
	struct GroupCommandPayload
	{
		GroupCommandOp op = GroupCommandOp::Invite;
		uint64_t accountId = 0;
		uint64_t characterId = 0;   ///< auteur de la commande
		std::string actorName;      ///< nom affiché de l'auteur
		std::string targetName;     ///< Invite / Kick
		uint8_t lootMode = 0;       ///< SetLootMode (WireLootMode)
	};
	std::vector<uint8_t> BuildGroupCommandPacket(const GroupCommandPayload& p);
	/// \return nullopt si tronqué, opération inconnue ou auteur nul.
	std::optional<GroupCommandPayload> ParseGroupCommandPayload(const uint8_t* payload, size_t payloadSize);

	/// Membre d'un groupe tel que le master le connaît.
	struct GroupMemberWire
	{
		uint64_t characterId = 0;
		std::string name;
		uint32_t shardId = 0;  ///< shard où il joue (0 = hors ligne)
		uint32_t currentHealth = 0, maxHealth = 0, currentMana = 0, maxMana = 0;
	};

	/// kOpcodeMasterToShardGroupState : état complet d'un groupe, poussé à chaque shard
	/// qui héberge un membre, plus les personnages qui n'en font plus partie
	/// (\p removedCharacterIds). groupId 0 : seulement des retraits.
	struct GroupStatePayload
	{
		uint32_t groupId = 0;
		uint64_t leaderCharacterId = 0;
		uint8_t lootMode = 0;
		std::vector<GroupMemberWire> members;
		std::vector<uint64_t> removedCharacterIds;
	};
	std::vector<uint8_t> BuildGroupStatePacket(const GroupStatePayload& p);
	/// \return nullopt si tronqué ou plus de 64 entrées.
	std::optional<GroupStatePayload> ParseGroupStatePayload(const uint8_t* payload, size_t payloadSize);

	/// Nature d'un avis de groupe destiné à un joueur.
	enum class GroupNoticeKind : uint8_t
	{
		InviteFrom = 1, ///< \p text = nom de l'inviteur (PartyInviteNotify côté client)
		Info = 2,       ///< message système (refus, joueur introuvable…)
	};

	/// kOpcodeMasterToShardGroupNotice.
	struct GroupNoticePayload
	{
		uint64_t characterId = 0;
		GroupNoticeKind kind = GroupNoticeKind::Info;
		std::string text;
	};
	std::vector<uint8_t> BuildGroupNoticePacket(const GroupNoticePayload& p);
	std::optional<GroupNoticePayload> ParseGroupNoticePayload(const uint8_t* payload, size_t payloadSize);

	/// kOpcodeShardToMasterGroupStats : vie et mana des membres de groupe présents sur le
	/// shard (≈ 1 Hz). Réutilise GroupMemberWire (nom et shard ignorés).
	struct GroupStatsPayload
	{
		std::vector<GroupMemberWire> entries;
	};
	std::vector<uint8_t> BuildGroupStatsPacket(const GroupStatsPayload& p);
	/// \return nullopt si tronqué ou plus de 512 entrées.
	std::optional<GroupStatsPayload> ParseGroupStatsPayload(const uint8_t* payload, size_t payloadSize);
}
