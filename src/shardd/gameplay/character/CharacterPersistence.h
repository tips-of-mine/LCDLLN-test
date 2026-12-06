#pragma once

#include "src/shared/core/Config.h"
#include "src/shardd/gameplay/crafting/CraftingSystem.h"
#include "src/shardd/gameplay/quest/QuestRuntime.h"
#include "src/shared/network/ReplicationTypes.h"
#include "src/shared/items/ItemDefinition.h"
#include "src/shared/world/MapDiscovery.h"

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::server
{
	/// Persisted character payload stored by the server save/load pipeline.
	struct PersistedCharacterState
	{
		/// Phase 3.7.5 — élargi à uint64 (character_id BIGINT UNSIGNED, valeur Hello).
		uint64_t characterKey = 0;
		uint32_t zoneId = 1;
		float positionMetersX = 0.0f;
		float positionMetersY = 0.0f;
		float positionMetersZ = 0.0f;
		uint32_t experiencePoints = 0;
		/// Niveau du personnage. 0 = absent du fichier (legacy / non encore écrit) →
		/// l'enter-world retombe sur le niveau de la DB. Renseigné par les level-ups runtime.
		uint32_t level = 0;
		uint32_t gold = 0;
		/// M35.1 — additional wallet currencies (mirrors MySQL player_wallet when present).
		uint32_t honor = 0;
		uint32_t badges = 0;
		uint32_t premiumCurrency = 0;
		StatsComponent stats{};
		std::vector<ItemStack> inventory;
		/// Chantier 2 SP-A — équipement porté (indexé par la valeur de
		/// engine::items::EquipmentSlot, 1..kEquipSlotCount ; index 0 inutilisé).
		std::array<uint32_t, engine::items::kEquipSlotCount + 1> equipment{};
		std::vector<QuestState> questStates;
		/// M29.2: persisted `/ignore` targets (display names, e.g. P12).
		std::vector<std::string> chatIgnoredDisplayNames;
		/// M29.2: when true, client may use admin chat commands (`/kick`, `/ban`, …).
		bool chatModeratorRole = false;
		/// M35.4 — gold returned by mail when outbid/offline auction delivery; merged on login.
		uint32_t mailboxGold = 0;
		/// M35.4 — items attached to mailbox (e.g. won auctions while offline).
		std::vector<ItemStack> mailboxItems;
		/// ETAPE2.1 — identifiants `character_mailbox.id` lus au chargement. La
		/// sauvegarde suivante supprime exactement ces lignes dans la même transaction
		/// que l'écriture du sac et de la bourse : le courrier n'est jamais compté deux
		/// fois ni perdu (une ligne non encore validée au chargement n'est pas touchée).
		/// Jamais écrit dans le fichier .ini.
		std::vector<uint64_t> mailboxClaimedIds;
		/// ETAPE2.5 — cases de la carte révélées pendant la session (par cellule,
		/// CellZoneId + masque). Fusionnées (OU) dans character_map_discovery par la
		/// sauvegarde en base. Jamais écrites dans le fichier .ini.
		std::vector<std::pair<uint32_t, engine::world::discovery::CellBitmap>> mapDiscoveryCells;
		/// Lore v1.0.114 — cimetières visités pendant la session (INSERT IGNORE dans
		/// character_graveyard_visits). Jamais écrits dans le fichier .ini.
		std::vector<std::string> graveyardVisits;
		/// Lore v1.0.114 — lieux secrets découverts pendant la session (INSERT IGNORE
		/// dans character_secret_discoveries). Jamais écrits dans le fichier .ini.
		std::vector<std::string> secretDiscoveries;
		/// Lore v1.0.114 — exploit des 666 cimetières atteint : INSERT IGNORE dans
		/// character_exploit_unlocks. Jamais écrit dans le fichier .ini.
		bool grantPilgrimExploit = false;
		/// v1.0.148 — exploits de défi débloqués pendant la session (codes du catalogue
		/// `exploits`, ex. plongeoir de Magistrya) : INSERT IGNORE dans
		/// character_exploit_unlocks. Jamais écrits dans le fichier .ini.
		std::vector<std::string> grantExploits;
		/// ETAPE2.6 — instantané restauré au chargement (character_snapshots.id, 0 =
		/// aucun). La sauvegarde suivante marque la demande de restauration appliquée,
		/// dans sa transaction. Jamais écrit dans le fichier .ini.
		uint64_t restoreSnapshotId = 0;
		/// M36.2 — known professions and skill levels (persisted per character).
		std::vector<ProfessionEntry> professions;
		/// Grimoire — 10 slots de barre d'action (slot i → spellId, "" = vide).
		std::array<std::string, 10> actionBarLayout{};
		/// Roadmap-3 (2026-07-19) — ceinture : 4 slots d'objets actifs
		/// (jetons "item:<id>", "" = vide). Clés belt.slot.N.
		/// Ceinture v2 (2026-07-20) — slots dynamiques (persistés belt.count +
		/// belt.slot.N ; rétro-compat : fichiers sans belt.count = 4 slots).
		std::vector<std::string> beltLayout{};
		/// SP-B — compétences par-classe déjà choisies (un skill par tier/niveau débloqué).
		std::vector<std::string> knownSkillIds;
		/// Anniversaires SP3 (2026-07-18) — expirations UTC (epoch ms) des
		/// gâteaux d'anniversaire possédés (clé = itemId 5101..5110). Posées à
		/// l'entrée en inventaire, consommées par la purge de minuit du shard.
		std::map<uint32_t, uint64_t> cakeExpiresAtMsUtcByItemId;
	};

	/// ETAPE2.1 — texte INI complet d'un personnage (format du fichier
	/// `persistence/characters/character_<id>.ini`, utilisé sans base de données).
	std::string SerializeCharacterState(const PersistedCharacterState& state);

	/// ETAPE2.1 — remplit \p outState depuis des clés INI déjà chargées (fichier
	/// ou charge utile en base). Les clés absentes prennent leur valeur par défaut.
	void ReadCharacterStateFromConfig(const engine::core::Config& persisted, uint64_t characterKey,
		PersistedCharacterState& outState);

	/// ETAPE2.1 — charge utile « progression » stockée en base
	/// (`character_progress.progress_payload`) : quêtes, joueurs ignorés, barre
	/// d'action, ceinture, gâteaux, compétences de classe, métiers. Même format
	/// clé=valeur que le fichier .ini, sans les données qui ont leurs propres
	/// colonnes ou tables (position, bourse, sac, équipement, courrier).
	std::string SerializeCharacterProgressPayload(const PersistedCharacterState& state);

	/// ETAPE2.1 — applique une charge utile progression sur \p state : seuls les
	/// champs listés ci-dessus sont remplacés, le reste de \p state est intact.
	void ApplyCharacterProgressPayload(std::string_view payload, PersistedCharacterState& state);

	/// Minimal file-backed character persistence store used by the server runtime.
	class CharacterPersistenceStore final
	{
	public:
		/// Capture the config used to resolve schema and save paths.
		explicit CharacterPersistenceStore(const engine::core::Config& config);

		/// Emit shutdown logs when the persistence store is destroyed.
		~CharacterPersistenceStore();

		/// Validate the configured schema/migration file before the server starts.
		bool Init();

		/// Release persistence resources and emit shutdown logs.
		void Shutdown();

		/// Load one character state if it was previously persisted.
		bool LoadCharacter(uint64_t characterKey, PersistedCharacterState& outState) const;

		/// Save one character state to the configured persistence location.
		bool SaveCharacter(const PersistedCharacterState& state) const;

	private:
		/// Build the relative content path used to store one character state file.
		std::string BuildCharacterStateRelativePath(uint64_t characterKey) const;

		engine::core::Config m_config;
		std::string m_schemaRelativePath;
		bool m_initialized = false;
	};
}
