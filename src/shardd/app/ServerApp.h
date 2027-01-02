#pragma once

#include "src/shardd/gameplay/auction/AuctionHouse.h"
#include "src/shardd/gameplay/character/CharacterPersistence.h"
#include "src/shardd/gameplay/character/CharacterSaveQueue.h"
#include "src/shardd/world/MapDiscoveryTracker.h"
#include "src/shardd/world/DiscoveryProgress.h"
#include "src/shardd/gameplay/character/CharacterStatsTables.h"
#include "src/shardd/gameplay/character/SpawnStatsResolver.h"
#include "src/shardd/gameplay/crafting/CraftingSystem.h"
#include "src/shared/crafting/ProfessionCatalog.h"
#include "src/shardd/gameplay/economy/CurrencyConfig.h"
#include "src/shardd/gameplay/gathering/GatheringSystem.h"
#include "src/shardd/gameplay/economy/PlayerWalletService.h"
#include "src/shardd/gameplay/trade/TradeSystem.h"
#include "src/shardd/gameplay/economy/VendorCatalog.h"
#include "src/shardd/gameplay/event/EventRuntime.h"
#include "src/shardd/gameplay/social/FriendSystem.h"
#include "src/shardd/gameplay/social/PartySystem.h"
#include "src/shardd/gameplay/quest/QuestRuntime.h"
#include "src/shardd/gameplay/spawner/SpawnerRuntime.h"
#include "src/shardd/gameplay/gm/GmPlaceDirectory.h" // ADM.1
#include "src/shardd/gameplay/gm/GmPlayerState.h"   // ADM.1
#include "src/shardd/gameplay/ambient/AmbientRoutine.h"
#include "src/shared/world/WorldClock.h"
#include "src/shared/weather/WeatherSchedule.h"
#include "src/shared/world/PopulationClass.h"
#include "src/shardd/gameplay/creature/CreatureArchetypeLibrary.h"
#include "src/shardd/gameplay/spell/SpellKitLibrary.h"
#include "src/shardd/gameplay/anniversary/CakeBuffLibrary.h" // SP3 anniversaires (2026-07-18)
#include "src/shardd/gameplay/spell/ClassSkillLibrary.h"
#include "src/shared/items/ItemCatalog.h"
#include "src/shared/core/Config.h"
#include "src/shared/net/ChatSystem.h"
#include "src/shardd/gameplay/chat/ChatCommandParser.h"
#include "src/shared/network/ReplicationTypes.h"
#include "src/shared/network/ShardPayloads.h"
#include "src/shared/network/UdpSecureChannel.h"
#include "src/shared/network/SnapshotDelta.h"
#include "src/shared/network/ReliableChannel.h"
#include "src/shared/movement/MovementRules.h"
#include "src/shardd/world/ShardPresenceService.h"
#include "src/shared/security/SecurityAuditLog.h"
#include "src/shardd/anticheat/AntiCheatGameplay.h"
#include "src/shared/network/ServerProtocol.h"
#include "src/shardd/world/SpatialPartition.h"
#include "src/shardd/world/TickScheduler.h"
#include "src/shardd/world/UdpTransport.h"
#include "src/shardd/world/UdpSessionTable.h"
#include "src/shardd/world/ZoneTransitions.h"
#include "src/shardd/world/RegionActivity.h"
#include "src/shardd/world/RegionLifecycle.h"
#include "src/shardd/world/PortalNetwork.h"
#include "src/shardd/world/DoorPassages.h"
#include "src/shardd/world/InstanceDirectory.h"
#include "src/shardd/world/Mechanisms.h"
#include "src/shardd/world/WorldBlockers.h"
#include "src/shardd/loot/LootRolls.h"
#include "src/shardd/world/QuestSpots.h"
#include "src/shardd/gameplay/quest/QuestDefense.h"
#include "src/shardd/gameplay/quest/QuestEscort.h"
#include "src/shardd/gameplay/quest/QuestStealth.h"
#include "src/shardd/world/QuestRoutes.h"
#include "src/shardd/gameplay/operation/OperationRuntime.h"
#include "src/shardd/gameplay/encounter/EncounterRuntime.h"
#include "src/shardd/world/LavaHazard.h"
#include "src/shardd/world/FallTracker.h"
#include "src/shardd/world/SeaLines.h"
#include "src/shardd/world/MobActivity.h"
#include "src/shardd/world/LoadShedding.h"
#include "src/shared/core/StallGuard.h"
#include "src/shardd/world/ShardMetrics.h"
#include "src/shardd/gameplay/character/CharacterSaveDiff.h"
#include "src/shardd/world/TickSlicing.h"
#include "src/shared/world/StartLocations.h"
#include "src/shared/world/WorldCells.h"

#include <array>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <map>
#include <cstddef>
#include <mutex>
#include <functional>
#include <optional>
#include <random>
#include <string>
#include <span>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

struct MYSQL; // ETAPE2.4 — WriteCharacterStateInTx (connexion fournie par l'appelant)

namespace engine::server
{
	/// Minimal mob AI states required by the authoritative aggro ticket.
	enum class MobAiState : uint8_t
	{
		Idle = 0,
		Patrol = 1,
		Aggro = 2,
		Return = 3,
		/// Playtest MOB-01 (20/12/2026) : l'animal s'enfuit (craintif, ou joueur bien plus fort),
		/// sans riposter, puis regagne son point d'attache.
		Flee = 4
	};

	/// One threat contribution stored on the mob authoritative table.
	struct ThreatEntry
	{
		EntityId entityId = 0;
		uint32_t threat = 0;
	};

	/// Combat SP3 — une aura active sur une entité (joueur ou mob). Les montants
	/// périodiques (`tickAmount`) sont FIGÉS à l'application (snapshot des stats
	/// du casteur) : un casteur déconnecté ne casse pas le tick.
	struct ActiveAura
	{
		std::string spellId;
		SpellEffectType type = SpellEffectType::DirectDamage;
		/// Pourcentage (Buff/Debuff/Slow) — 0 pour les effets périodiques.
		float percent = 0.0f;
		/// Montant par tick (DoT = dégâts, HoT = soin) — 0 pour les effets %.
		uint32_t tickAmount = 0;
		uint32_t tickPeriodMs = 0;
		uint64_t expiresAtMs = 0;
		uint64_t nextTickAtMs = 0;
		uint8_t stacks = 1;
		EntityId casterEntityId = 0;
	};

	/// Visibility mode applied to one authoritative loot bag.
	enum class LootVisibility : uint8_t
	{
		Owner = 0,
		Public = 1
	};

	/// Runtime status stored for one dynamic zone event.
	enum class DynamicEventStatus : uint8_t
	{
		Idle = 0,
		Active = 1,
		Cooldown = 2
	};

	/// One row loaded from the loot table data file.
	struct LootTableEntry
	{
		uint32_t sourceArchetypeId = 0;
		ItemStack item{};
		LootVisibility visibility = LootVisibility::Owner;
		/// Loot réel (2026-07-19) — probabilité de drop en % (1..100 ;
		/// colonne optionnelle du fichier texte, défaut 100 = toujours).
		uint8_t dropChancePct = 100;
		/// Quantité aléatoire uniforme [minCount, maxCount] quand
		/// maxCount > 0 ; sinon quantité FIXE = item.quantity (rétro-compat).
		uint32_t minCount = 0;
		uint32_t maxCount = 0;
	};

	/// One connected client tracked by endpoint and assigned server id.
	struct ConnectedClient
	{
		Endpoint endpoint{};
		uint32_t clientId = 0;
		uint32_t zoneId = 1;
		EntityId entityId = 0;
		uint32_t archetypeId = 1;
		uint32_t lastInputSequence = 0;
		/// TA.3 — timeout zombie : rafraichi a chaque Hello/Input (UDP). Utilise par
		/// EvictIdleClients pour evincer un client qui ne souffle plus depuis > N ticks
		/// (le NetServer TCP a son propre timeout, mais l'UDP gameplay non — sans ca,
		/// les avatars de joueurs deconnectes restent broadcastes indefiniment).
		uint64_t lastUdpActivityAtMs = 0;
		/// Phase 3.7.5 — élargi à uint64 pour porter le character_id complet.
		uint64_t helloNonce = 0;
		uint64_t persistenceCharacterKey = 0;
		/// Combat SP2 — position de réapparition (mémorisée en fin d'admission,
		/// après résolution de la position persistée/DB). Utilisée par
		/// HandleRespawnRequest ; le « spawn de zone » V1 = point d'entrée en monde.
		float spawnPositionMetersX = 0.0f;
		float spawnPositionMetersY = 0.0f;
		float spawnPositionMetersZ = 0.0f;
		/// Combat SP3 — profil de classe ("melee", "tank", …) résolu à l'enter-world
		/// via factions.json ; vide = pas de kit de sorts (perso legacy / no-DB).
		std::string profileId;
		/// Combat SP3 — ressource secondaire runtime (le coût des sorts est en %
		/// du max ; régénérée par RegenerateResources : 5 %/s hors combat, 2 %/s
		/// en combat — décision utilisateur).
		uint32_t currentResource = 0;
		uint32_t maxResource = 0;
		/// Accumulateur fractionnaire de régénération (la régén par tick < 1).
		float resourceRegenCarry = 0.0f;
		/// Playtest du 17/12/2026 (soir, « les PV ne remontent pas ») : fraction de PV accumulée par
		/// la régénération hors combat (RegenerateResources), appliquée par points entiers.
		float healthRegenCarry = 0.0f;
		/// Playtest du 18/12/2026 — dernier envoi (ms) des PV régénérés au joueur lui-même : les
		/// snapshots l'excluent de sa propre réplication, son HUD n'en voyait rien.
		uint64_t lastHealthSyncSentMs = 0;
		/// Timestamp ms de la dernière implication dans un CombatEvent (attaquant
		/// ou cible) ; « en combat » = moins de 5 s.
		uint64_t lastCombatInvolvementMs = 0;
		/// Combat SP3 — throttle d'envoi des ResourceUpdate (au plus 1 / 500 ms).
		uint64_t lastResourceUpdateSentMs = 0;
		uint32_t lastResourceUpdateSentValue = 0;
		/// Correction SP1 — throttle d'envoi des ForcePosition anti-triche
		/// (au plus 1 / 500 ms ; les respawns/téléports ne sont pas throttlés).
		uint64_t lastForcePositionSentMs = 0;
		/// ETAPE3.3 — raison du dernier ForcePosition (renvoyée telle quelle si le client
		/// reste dans l'ancienne époque de mouvement).
		uint8_t lastForcePositionReason = 0;
		/// ETAPE3.3 — état de mouvement officiel (règles partagées MovementRules.h) :
		/// position tranchée, budget de temps, saut et esquive en cours.
		engine::movement::MovementState movement;
		/// ETAPE3.3 — époque de mouvement : incrémentée à chaque ForcePosition ; les
		/// commandes d'une autre époque (parties avant le téléport) sont ignorées.
		uint16_t moveEpoch = 0;
		/// ETAPE3.3 — dernier MoveCorrection envoyé (horloge monotone, ms), pour en
		/// envoyer au plus un toutes les kMoveCorrectionIntervalMs.
		uint64_t lastMoveCorrectionSentMs = 0;
		/// ETAPE3.3 — vitesse horizontale maximale autoritaire (m/s) : la plus grande des
		/// allures dérivées (classe, équipement, auras). 13 m/s tant que les stats ne
		/// sont pas calculées (valeur par défaut du client).
		float maxMoveSpeed = 13.0f;
		/// Combat SP3 — auras actives (buffs, HoT, debuffs subis).
		std::vector<ActiveAura> auras;
		/// Roadmap-3 (2026-07-19) — Ceinture : 4 slots d'objets ACTIFS
		/// (jetons "item:<id>" : gâteaux, potions, nourriture ; "" = vide).
		/// Autoritaire (validée par HandleSetBeltLayout : objet possédé et
		/// activable) et persistée (belt.slot.N).
		/// Ceinture v2 (2026-07-20) — slots d'objets actifs, taille VARIABLE.
		/// La capacité ACTIVE = BeltCapacity() (ceinture équipée en Waist,
		/// max 12 ; 0 SANS ceinture — retour joueur 2026-07-21). Retirer la
		/// ceinture VIDE ce vecteur (les cases ne sont que des références vers
		/// le sac) ; seuls les index < capacité sont activables/envoyés.
		std::vector<std::string> beltLayout{};
		/// Anniversaires SP3 (2026-07-18) — gâteau ACTIF (0 = aucun). Posé par
		/// un CastRequest "item:<id>" ; le buff est entretenu par TickCakeBuffs
		/// tant que le gâteau reste slotté ET possédé ; NON persisté (à
		/// réactiver après reconnexion — geste volontaire du joueur).
		uint32_t activeCakeItemId = 0;
		/// Anniversaires SP3 — expiration UTC (epoch ms) par gâteau possédé :
		/// posée à l'entrée en inventaire (fin du jour UTC courant), consommée
		/// par la purge de minuit de TickCakeBuffs. Persistée
		/// (clés cake_expiry.<itemId> du fichier personnage).
		std::map<uint32_t, uint64_t> cakeExpiresAtMsUtcByItemId;
		/// Combat SP3 — cast en cours (vide = aucun). Annulé si le joueur meurt ou
		/// se déplace de plus de 0,5 m pendant l'incantation.
		std::string activeCastSpellId;
		uint64_t castFinishAtMs = 0;
		float castStartPosX = 0.0f;
		float castStartPosZ = 0.0f;
		EntityId castTargetEntityId = 0;
		/// Combat SP3 — cooldowns par sort (spellId → fin de cooldown en ms).
		std::unordered_map<std::string, uint64_t> spellCooldownUntilMs;
		/// TD.5 — nom du personnage choisi par le joueur (cf. table SQL characters.name).
		/// Chargé depuis la DB (LoadSpawnFromDb) si le shard a un pool MySQL configuré ;
		/// sinon (mode no-DB) repris du push master AdmitCharacter via
		/// AdmittedCharacterRegistry::AdmittedCharacterName. Recopié dans chaque
		/// SnapshotEntity pour ce client → les avatars distants peuvent afficher le vrai
		/// nom dans leur plaque (au lieu du fallback "P<clientId>").
		std::string characterName;
		/// TD.6 — genre du personnage ("male"/"female", cf. migration 0067). Même chaîne
		/// d'acquisition que `characterName` : LoadSpawnFromDb avec pool DB, sinon via
		/// AdmittedCharacterRegistry::AdmittedGender. Recopié dans chaque SnapshotEntity
		/// pour permettre au client de sélectionner le mesh skinné des avatars distants.
		std::string gender;
		/// R1-A — faction et classe du personnage (table characters.faction/class, chargées au
		/// Hello via LoadSpawnFromDb). Alimentent le moteur de stats (ResolveSpawnHealth) pour
		/// calculer les PV max à l'enter-world. Vides si char legacy / mode no-DB → le resolver
		/// renvoie resolved=false et les PV par défaut (kDefaultPlayerHealth) sont conservés.
		std::string factionId;
		std::string classId;
		/// Monde « Royaumes » — race du personnage (characters.race_str, chargée au Hello
		/// via LoadSpawnFromDb). Repli du départ (v1.0.61 : la faction `factionId` prime)
		/// quand la position sauvegardée est hors du monde généré. Vide en mode no-DB →
		/// race par défaut du monde.
		std::string raceId;
		uint32_t experiencePoints = 0;
		/// Compte propriétaire (résolu au Hello via AdmittedCharacterRegistry). Clé de la
		/// présence unifiée (ShardPresenceService) ; 0 si non résolu (registre absent).
		uint64_t accountId = 0;
		/// Roadmap-7 — guilde du compte (snapshot à l'enter-world, poussé par le master
		/// dans kOpcodeMasterToShardAdmitCharacter et résolu au Hello via
		/// AdmittedCharacterRegistry::AdmittedGuildId). 0 = sans guilde / master legacy.
		/// Consommé par TickCakeBuffs pour partager le buff gâteau aux co-membres de
		/// guilde connectés à portée (dette #991).
		uint64_t guildId = 0;
		/// ETAPE1.2 — génération du verrou de propriété attribuée par le master à
		/// l'entrée en jeu (AdmittedCharacterRegistry::AdmittedOwnerGeneration, résolue au
		/// Hello). Présentée à chaque sauvegarde : 0 = master legacy (pas de verrou).
		uint64_t ownerGeneration = 0;
		/// ETAPE2.1 — `character_mailbox.id` fusionnés à la connexion. Chaque
		/// sauvegarde supprime exactement ces lignes (idempotent) : le courrier
		/// fusionné ne revient jamais.
		std::vector<uint64_t> mailboxClaimedIds;
		/// FIX.4 — amis acceptés (character_id), lus en base à la connexion et à chaque
		/// changement : sert à prévenir seulement eux des changements de présence.
		std::vector<uint64_t> friendCharacterKeys;
		/// ETAPE2.5 — carte à découvrir : cases révélées pendant la session autour de
		/// la position autoritaire (monde en cellules). Écrites à chaque sauvegarde.
		MapDiscoveryTracker mapDiscovery;
		/// Lore v1.0.114 — cimetières visités et lieux secrets découverts du personnage
		/// (chargés au Hello, nouveautés écrites à chaque sauvegarde). Non chargé (base
		/// absente, migration 0086 manquante) : suivi désactivé pour la session.
		CharacterDiscoveryProgress discovery;
		/// v1.0.148 — codes des exploits déjà débloqués par le personnage (lus au Hello avec
		/// l'exploration ; vide si la base est absente) : un exploit de défi n'est annoncé
		/// qu'une fois.
		std::vector<std::string> unlockedExploits;
		/// v1.0.148 — exploits de défi débloqués pendant la session : écrits (INSERT IGNORE
		/// dans character_exploit_unlocks) à chaque sauvegarde de la session.
		std::vector<std::string> sessionExploitGrants;
		/// v1.0.148 — suivi de chute (dégâts sur la terre, défis de saut), FallTracker.
		FallState fall;
		/// Seconde carte (Les Enfers) — état de passage des portails entre cartes
		/// (réarmement 5 s après la sortie du rayon). Désarmé à la connexion.
		PortalTravelState portalTravel;
		/// Lore v1.0.141 (Camp de l'Oracle) — état des passages conditionnels d'une même
		/// carte (portes du rocher de l'Oracle) : réarmement 5 s, refus signalé une fois.
		DoorPassageTravelState doorPassageTravel;
		/// v1.0.146 — exemplaire de carte instanciée où se trouve le joueur (0 = aucun ;
		/// zoneId vaut alors InstanceDirectory::ZoneIdOf(instanceId)), carte du modèle
		/// (géométrie : ClientCellMap) et zone cellule du modèle (annoncée au client,
		/// qui charge la carte du modèle ; le shard garde la zone de l'exemplaire).
		uint32_t instanceId = 0;
		engine::world::cells::CellMap instanceMap = engine::world::cells::CellMap::Interieurs;
		uint32_t instanceTemplateZoneId = 0;
		/// v1.0.146 — point de retour devant la porte (renvoi, sortie, sauvegarde) : la carte
		/// et le point d'arrivée du passage `to_instance` franchi.
		engine::world::cells::CellMap instanceReturnMap = engine::world::cells::CellMap::Royaumes;
		float instanceReturnX = 0.0f, instanceReturnY = 0.0f, instanceReturnZ = 0.0f;
		/// v1.0.146 (I6 b) — shard d'origine d'un joueur venu par transfert (shard d'instances ;
		/// 0 = exemplaire local). Sa sortie le renvoie à ce shard par le master.
		uint32_t instanceSourceShardId = 0;
		/// v1.0.146 — sorti de l'exemplaire, en attente du transfert vers le shard d'origine :
		/// reste sur place (géométrie du modèle), sauvegardé devant la porte.
		bool instanceReturnPending = false;
		/// v1.0.146 — instant (ms monotones) de la dernière demande de transfert (0 = aucune).
		uint64_t instanceTransferSentMs = 0;
		/// Lot 5 (10/12/2026) — difficulté choisie pour les prochains donjons que ce joueur
		/// OUVRE ("" ou "normal", "heroic", "mythic"). Vaut pour la session ; un exemplaire
		/// déjà ouvert par son groupe garde la sienne.
		std::string instanceDifficulty;
		/// Boîte à outils (07/12/2026) — portée (exemplaire et carte) dont l'état complet des
		/// objets à deux états a été envoyé à ce client (0 = jamais ; ServerAppMechanisms.cpp).
		uint64_t mechanismScopeSent = 0;
		/// Lot 3 (08/12/2026) — la mort en cours a déjà été signalée au moteur de quêtes
		/// (échec des quêtes « failOnDeath ») ; remis à faux quand le joueur revit.
		bool questDeathSeen = false;
		/// Lot 3 bis — dernière jauge d'alerte envoyée (StealthAlert) : niveau, état, secondes.
		/// Sert à n'envoyer le message qu'au changement.
		uint8_t stealthSentLevel = 0;
		uint8_t stealthSentState = 0;
		uint8_t stealthSentSeconds = 0;
		/// Lot 3 bis — instant (ms monotones) jusqu'auquel la jauge reste sur « alarme donnée »
		/// après un échec d'infiltration (aucun autre StealthAlert n'est envoyé d'ici là).
		uint64_t stealthGeneralUntilMs = 0;
		/// METEO.1 — dernière météo envoyée (WeatherUpdate) : renvoyée seulement au changement.
		/// weatherSent faux = jamais envoyée ; weatherMap = carte de cet envoi.
		bool weatherSent = false;
		engine::world::cells::CellMap weatherMap = engine::world::cells::CellMap::Royaumes;
		WeatherUpdateMessage weatherLast{};
		/// v1.0.123 — temps passé dans la lave des Enfers (mort à 3 s, LavaHazard).
		LavaExposureState lavaExposure;
		/// v1.0.125 — bateau à bord duquel est le joueur (index BoatFleet), -1 = à terre.
		/// À bord, `movement` (et donc les Input / MoveCorrection) est dans le REPÈRE DU
		/// BATEAU ; position* = position monde recalculée à chaque tick (TickBoats).
		int32_t boatIndex = -1;
		/// v1.0.125 — départs du bateau déjà payés par ce passager (BoatPose::departures).
		int64_t boatDeparturesPaid = 0;
		/// ETAPE2.6 — instantané restauré à la connexion (0 = aucun) ; recopié dans
		/// chaque sauvegarde (marque la demande appliquée, sans effet ensuite).
		uint64_t restoreSnapshotId = 0;
		/// Niveau du personnage (table characters.level, chargé au Hello via LoadSpawnFromDb).
		/// Reporté au master dans le heartbeat enrichi (présence web-portal).
		uint32_t level = 1;
		uint32_t gold = 0;
		/// M35.1 — additional currencies (wallet); gold remains primary trade currency.
		uint32_t honor = 0;
		uint32_t badges = 0;
		uint32_t premiumCurrency = 0;
		float positionMetersX = 0.0f;
		float positionMetersY = 0.0f;
		float positionMetersZ = 0.0f;
		float yawRadians = 0.0f;
		float velocityMetersPerSecondX = 0.0f;
		float velocityMetersPerSecondY = 0.0f;
		float velocityMetersPerSecondZ = 0.0f;
		/// TD.8 — état d'animation reporté par le client (valeur d'AvatarAnimState). Recopié
		/// dans chaque SnapshotEntity pour que les autres joueurs voient emotes/roulades/etc.
		uint8_t animationState = 0;
		uint32_t stateFlags = 0;
		StatsComponent stats{};
		CombatComponent combat{};
		CellCoord currentCell{};
		bool hasCell = false;
		bool hasReplicatedState = false;
		std::vector<CellCoord> interestCells;
		std::vector<EntityId> interestEntityIds;
		std::vector<EntityId> replicatedEntityIds;
		/// ETAPE3.2 — snapshots envoyés à ce client (base acquittée, numérotation) :
		/// chaque snapshot part en delta par rapport au dernier acquitté.
		engine::network::snapshot::SnapshotSender snapshotSender;
		/// ETAPE3.4 (chantier 4.4) — canal fiable de la session (messages qui ne doivent
		/// pas se perdre : inventaire, butin, échange, chat, demandes du joueur…). Neuf
		/// à chaque nouveau client (un Hello répété garde le canal en cours).
		engine::network::reliable::ReliableChannel reliable;
		/// ETAPE3.2 (chantier 4.5) — dernière cible visée (attaque ou sort) : toujours
		/// gardée dans les snapshots, même au-delà du plafond d'entités.
		EntityId lastTargetEntityId = 0;
		std::vector<ItemStack> inventory;
		/// Chantier 2 SP-A — équipement porté. Indexé par la valeur de
		/// engine::items::EquipmentSlot (1..kEquipSlotCount) ; index 0 (None) inutilisé.
		/// 0 = slot vide, sinon itemId. Persisté + poussé au client via EquipmentUpdate.
		std::array<uint32_t, engine::items::kEquipSlotCount + 1> equipment{};
		std::vector<QuestState> questStates;
		/// M29.2: ignored chat senders (display names, persisted).
		std::vector<std::string> chatIgnoredDisplayNames;
		/// M29.2: may use `/kick`, `/ban`, `/mute`, `/announce`.
		bool chatModeratorRole = false;
		/// M29.2: block chat sends until this tick (0 = not muted).
		uint32_t chatMutedUntilServerTick = 0;
		/// CMB-11 (02/01/2027) — bêtes d'élevage tuées sous les yeux d'un habitant, oubliées après
		/// npc_reaction::kTheftMemorySeconds sans nouveau vol.
		uint32_t livestockThefts = 0;
		uint32_t lastTheftTick = 0;
		/// M36.2: known crafting professions and skill levels.
		std::vector<ProfessionEntry> professions;
		/// Grimoire — 10 slots de barre d'action (slot i → spellId, "" = vide).
		std::array<std::string, 10> actionBarLayout{};
		/// SP-B — compétences par-classe déjà choisies (un skill par tier/niveau débloqué).
		std::vector<std::string> knownSkillIds;
		/// ADM.1 — pouvoirs de maître de jeu de la session (vitesse, vol, gel…). Non
		/// persisté : une reconnexion remet l'état neutre.
		gm::GmPlayerState gm;
	};

	/// Minimal authoritative mob replicated through the same interest system as players.
	struct MobEntity
	{
		EntityId entityId = 0;
		uint32_t zoneId = 1;
		uint32_t archetypeId = 0;
		float positionMetersX = 0.0f;
		float positionMetersY = 0.0f;
		float positionMetersZ = 0.0f;
		float yawRadians = 0.0f;
		float velocityMetersPerSecondX = 0.0f;
		float velocityMetersPerSecondY = 0.0f;
		float velocityMetersPerSecondZ = 0.0f;
		uint32_t stateFlags = 0;
		StatsComponent stats{};
		CombatComponent combat{};
		float homePositionMetersX = 0.0f;
		float homePositionMetersY = 0.0f;
		float homePositionMetersZ = 0.0f;
		float patrolTargetMetersX = 0.0f;
		float patrolTargetMetersZ = 0.0f;
		float leashDistanceMeters = 0.0f;
		float moveSpeedMetersPerSecond = 0.0f;
		MobAiState aiState = MobAiState::Idle;
		EntityId aggroTargetEntityId = 0;
		/// Playtest MOB-01 (20/12/2026) — fuite : joueur fui et fin de la fuite (tick serveur).
		EntityId fleeFromEntityId = 0;
		uint32_t fleeUntilTick = 0;
		uint32_t nextAiTick = 0;
		uint32_t nextPatrolTick = 0;
		uint32_t owningSpawnerIndex = 0;
		uint32_t owningSpawnerSlot = 0;
		uint32_t owningEventIndex = 0;
		uint32_t owningEventPhaseIndex = 0;
		bool patrolForward = true;
		bool pendingDespawn = false;
		bool isDynamicEventMob = false;
		std::vector<ThreatEntry> threatTable;
		bool hasSpawnedLoot = false;
		/// Combat SP1 — XP attribuée au(x) tueur(s), copiée depuis l'archétype au
		/// spawn (0 = fallback sur kBaseXpPerMobKill, mob d'avant le catalogue).
		uint32_t xpReward = 0;
		/// Combat SP3 — auras actives (DoT, ralentissements, debuffs).
		std::vector<ActiveAura> auras;
		/// Combat SP4 — throttle du push ThreatUpdate (≤ 1/s et sur changement).
		uint64_t lastThreatPushMs = 0;
		uint64_t lastThreatHash = 0;
		/// Monde vivant — PNJ d'ambiance (archétype behavior.kind = ambient) :
		/// IA de routine (UpdateAmbientMob), jamais d'aggro.
		bool ambient = false;
		/// Les joueurs peuvent-ils lui infliger des dégâts ? (archétype)
		bool attackable = true;
		/// Seconde carte (Les Enfers) — vrai si l'archétype attaque à vue certaines
		/// races (behavior.hostileToRaces, ex. gardes de la Légion contre les humains) :
		/// le PNJ d'ambiance quitte alors sa routine pour combattre (UpdateMobAi).
		bool raceHostile = false;
		/// CMB-09 / CMB-10 (02/01/2027) — PNJ paisible que l'on peut frapper et tuer, et garde
		/// (behavior.mortal, behavior.guard). Voir ServerAppNpcReactions.cpp.
		bool mortal = false;
		bool guard = false;
		bool guardFight = false;          ///< garde aux prises avec un agresseur
		bool guardWarning = false;        ///< il accourt et menace, sans frapper (guardFight vrai aussi)
		uint32_t guardWarnUntilTick = 0;  ///< fin de la menace si le joueur se tient tranquille
		uint32_t npcHits = 0;             ///< coups reçus depuis le dernier retour au calme
		uint32_t npcLastHitTick = 0;
		uint32_t npcNextSpeechTick = 0;   ///< pas de réplique avant ce tick
		float guardAnchorX = 0.0f;        ///< où le garde a pris l'agresseur en chasse
		float guardAnchorZ = 0.0f;
		/// Monde vivant — état de la routine (cible, pause, retour au logis).
		ambient::RoutineState routine;
		/// Hors horaire et arrivé chez lui : à retirer sans délai de respawn.
		bool scheduleRetired = false;
		/// ADM.6 — apparu par un maître de jeu (/npc add) : hors spawner, retiré à sa mort.
		bool gmSpawned = false;
		/// Rencontres (07/12/2026) — ni butin ni expérience à sa mort : membre relevé d'un groupe
		/// lié ou renfort périodique d'un boss (sinon ces mobs sans fin seraient une source de gains).
		bool noRewards = false;
		/// Lot 3 bis (09/12/2026) — PNJ escorté ou chariot : ne mène aucune IA, il marche vers
		/// (questMoveX, questMoveZ) tant que questMoving est vrai (ServerAppQuestRoutes.cpp).
		bool questScripted = false;
		/// Lot 3 bis — garde d'infiltration : hors combat, il suit sa ronde comme un PNJ
		/// escorté (questMoving / questMove*) au lieu d'errer ; en combat, IA ordinaire.
		bool questGuard = false;
		bool questMoving = false;
		float questMoveX = 0.0f;
		float questMoveZ = 0.0f;
		/// Altitude (m) de la cible de marche : le shard ne connaît pas le relief, l'altitude
		/// du marcheur est donc interpolée jusqu'à celle du point visé (StepQuestScriptedMob).
		float questMoveY = 0.0f;
		/// Lot 3 bis — créature d'embuscade : sans joueur à combattre, elle s'en prend à cette
		/// créature (le PNJ escorté). 0 = aucune.
		EntityId questPreyEntityId = 0;
		/// POP.1 — classe de population (A interactif, B combat, C figurant), fixée
		/// au spawn. Classification seule : aucun comportement n'en dépend encore
		/// (journaux, métriques lcdlln_shard_population). Défaut B : mobs
		/// d'événements dynamiques.
		engine::world::PopulationClass populationClass = engine::world::PopulationClass::Combat;
		/// ETAPE4.1 (chantier 2.2) — sommeil : endormi = ni IA ni déplacement (aucun
		/// joueur à moins de server.mob_ai.wake_radius_m depuis sleep_delay_s).
		mob_activity::SleepState sleep;
		/// ETAPE4.1 (chantier 2.3) — tick de la dernière décision d'IA (0 = jamais) :
		/// le pas de déplacement couvre le temps écoulé depuis (rattrapage).
		uint32_t lastAiTick = 0;
		/// ETAPE4.1 — durée (s) couverte par la décision d'IA en cours (MoveMobTowards).
		float aiStepSeconds = 0.1f;
		/// ETAPE4.1 — tick d'apparition (départ du délai de sommeil si aucun joueur vu).
		uint32_t spawnTick = 0;
		/// ETAPE4.4 — graine de l'agenda (identifiant du spawner + emplacement) : même
		/// PNJ, même journée, quel que soit le moment où il apparaît.
		uint64_t agendaSeed = 0;
	};

	/// One spawn slot tracked by the authoritative spawner runtime.
	struct SpawnerSlotState
	{
		EntityId mobEntityId = 0;
		uint32_t nextRespawnTick = 0;
	};

	/// One loaded spawner with runtime activation and respawn state.
	struct SpawnerRuntimeState
	{
		SpawnerDefinition definition{};
		CellCoord centerCell{};
		/// Monde « Royaumes » — vrai si le spawner appartient à une cellule de 10 km ;
		/// il n'est alors évalué que si sa région (\ref regionCell) est active.
		bool inCellWorld = false;
		/// Région du spawner : cellule de SA position, sur la carte de sa zone.
		engine::world::cells::MapCell regionCell{};
		bool isActive = false;
		/// ETAPE4.3 (chantier 2.4) — tick où le spawner est devenu inactif (plus aucun
		/// joueur à portée) : ses mobs restent server.spawners.despawn_grace_s avant
		/// d'être retirés (pas d'apparitions / disparitions en rafale en bordure).
		uint32_t inactiveSinceTick = 0;
		/// POP.1 — classe de population effective des mobs de ce spawner (déclarée
		/// et validée, ou déduite de l'archétype), résolue une fois à l'init.
		engine::world::PopulationClass populationClass = engine::world::PopulationClass::Combat;
		std::vector<SpawnerSlotState> slots;
	};

	/// One dynamic event runtime state advanced by the authoritative server tick.
	struct DynamicEventState
	{
		DynamicEventDefinition definition{};
		DynamicEventStatus status = DynamicEventStatus::Idle;
		uint32_t currentPhaseIndex = 0;
		uint32_t currentPhaseProgress = 0;
		uint32_t nextTriggerTick = 0;
		uint32_t cooldownUntilTick = 0;
		std::vector<EntityId> phaseMobEntityIds;
		std::vector<uint32_t> participantClientIds;
	};

	/// Minimal authoritative loot bag spawned from a mob death.
	struct LootBagEntity
	{
		EntityId entityId = 0;
		uint32_t zoneId = 1;
		uint32_t archetypeId = 0;
		float positionMetersX = 0.0f;
		float positionMetersY = 0.0f;
		float positionMetersZ = 0.0f;
		float yawRadians = 0.0f;
		float velocityMetersPerSecondX = 0.0f;
		float velocityMetersPerSecondY = 0.0f;
		float velocityMetersPerSecondZ = 0.0f;
		uint32_t stateFlags = 0;
		LootVisibility visibility = LootVisibility::Owner;
		EntityId ownerEntityId = 0;
		std::vector<ItemStack> items;
	};

	class AdmittedCharacterRegistry;
	namespace db { class ConnectionPool; class SqlPreparedStatementCache; }

	/// Headless authoritative server skeleton with fixed ticks, replication and minimal combat.
	class ServerApp final
	{
	public:
		/// Store the merged config used by the server runtime.
		explicit ServerApp(engine::core::Config config);

		/// Ensure transport resources are released on teardown.
		~ServerApp();

		/// Initialize transport, scheduler and runtime settings.
		bool Init();

		/// Run the fixed tick loop until a stop is requested.
		int Run();

		/// Request a graceful shutdown from the main loop.
		void RequestStop();

		/// Release transport resources and emit shutdown logs.
		void Shutdown();

		/// TA.3 : gate de session. Si défini, HandleHello n'accepte un Hello que si son
		/// nonce (character_id) est admis dans ce registre (rempli par le handshake TCP au
		/// vu du ticket signé). Non défini → comportement historique (build Windows). Le
		/// registre appartient à l'appelant (shardd/main_linux) et doit survivre à ServerApp.
		void SetAdmittedCharacterRegistry(AdmittedCharacterRegistry* registry) { m_admittedRegistry = registry; }

		/// Présence enrichie (web-portal) : snapshot thread-safe des joueurs en jeu
		/// `{accountId, characterId, level, zoneId}`. Publié à chaque TickOnce (thread
		/// gameplay) et lu ici depuis un AUTRE thread (boucle shard→master). Renvoie une
		/// copie sous mutex. accountId est résolu via l'AdmittedCharacterRegistry ; une
		/// entrée dont l'accountId n'a pu être résolu (0) est omise.
		std::vector<engine::network::ShardPlayerPresence> GetPlayerPresenceSnapshot() const;

		/// ETAPE5.4 — métriques de jeu publiées à 1 Hz par le thread de tick (lecture
		/// thread-safe : /metrics du shard, contre-pression du heartbeat).
		const ShardMetricsBoard& MetricsBoard() const { return m_metricsBoard; }

		/// ETAPE5.6 — demande de prélèvement d'or pour un courrier (opcode 213), reçue par le
		/// thread principal du shard. Thread-safe : traitée au prochain tick ; la réponse (214)
		/// est déposée dans la boîte d'envoi (TakeMasterOutbox).
		void EnqueueMailDebit(const engine::network::MailDebitPayload& debit);
		/// ETAPE5.6 — courrier déposé pour \p characterId (opcode 215) : crédité au prochain
		/// tick si le personnage est connecté ici (sinon à sa connexion). Thread-safe.
		void EnqueueMailboxPoke(uint64_t characterId);
		/// ETAPE5.6 — réponses à envoyer au master (opcode 214, paquet construit par
		/// l'appelant). Thread-safe ; vide la boîte.
		std::vector<engine::network::MailDebitResultPayload> TakeMasterOutbox();

		/// ADM.0 — commande de jeu (MJ) relayée par le master (opcode 216), reçue par le
		/// thread principal du shard. Thread-safe : exécutée au prochain tick (au plus
		/// kMaxGmCommandsPerTick par tick) ; le résultat est déposé pour TakeGmCommandResults.
		void EnqueueGmCommand(const engine::network::GmCommandRequestPayload& request);
		/// ADM.0 — résultats à renvoyer au master (opcode 217, paquet construit par
		/// l'appelant : ShardPayloads n'est pas compilé dans server_app WIN32). Thread-safe.
		std::vector<engine::network::GmCommandResultPayload> TakeGmCommandResults();

		/// v1.0.146 — contexte de transfert reçu du master (opcode 219 : arrivée sur le shard
		/// d'instances, ou renvoi faute de shard d'arrivée). Thread-safe ; traité au tick.
		void EnqueueInstanceArrival(const engine::network::InstanceTransferPayload& arrival);
		/// v1.0.146 — demandes de transfert à envoyer au master (opcode 218, paquet construit
		/// par l'appelant). Thread-safe ; vide la boîte.
		std::vector<engine::network::InstanceTransferPayload> TakeInstanceTransfers();
		/// v1.0.146 — identifiant attribué par le master (0 = pas de master) : préfixe des clés
		/// de groupe, transferts possibles. Thread-safe.
		void SetMasterShardId(uint32_t shardId) { m_masterShardId.store(shardId, std::memory_order_relaxed); }

		/// Lot 3.4 — état d'un groupe tenu par le master (opcode 222). Thread-safe ; appliqué au tick.
		void EnqueueGroupState(const engine::network::GroupStatePayload& state);
		/// Lot 3.4 — avis de groupe pour un joueur (opcode 223). Thread-safe ; appliqué au tick.
		void EnqueueGroupNotice(const engine::network::GroupNoticePayload& notice);
		/// Lot 3.4 — commandes de groupe à transmettre au master (221). Thread-safe ; vide la boîte.
		std::vector<engine::network::GroupCommandPayload> TakeGroupCommands();
		/// Lot 3.4 — vie et mana des membres de groupe à transmettre (224), ≈ 1 Hz. Thread-safe.
		std::vector<engine::network::GroupStatsPayload> TakeGroupStats();

		/// TA.4 : pool MySQL (même base que le master) d'où lire la position de spawn
		/// (table characters) au HandleHello. Optionnel : absent → spawn depuis le fichier
		/// (build Windows ou DB non configurée). Possédé par l'appelant.
		void SetCharacterDbPool(db::ConnectionPool* pool) { m_characterDbPool = pool; }

		/// M35.1 — add currency to a connected player (caps enforced).
		bool TryAddCurrency(uint32_t clientId, uint8_t currencyId, uint64_t amount, std::string& outError);

		/// M35.1 — subtract currency from a connected player (overdraft prevented).
		bool TrySubtractCurrency(uint32_t clientId, uint8_t currencyId, uint64_t amount, std::string& outError);

		/// M35.1 — transfer currency between two connected players (atomic single-threaded).
		bool TryTransferCurrency(
			uint32_t fromClientId,
			uint32_t toClientId,
			uint8_t currencyId,
			uint64_t amount,
			std::string& outError);

	private:
		/// Return a mutable connected client by stable client id, or nullptr.
		ConnectedClient* FindConnectedClient(uint32_t clientId);
		/// Clamp and validate the configured fixed tick rate.
		uint16_t ResolveTickHz() const;

		/// Clamp and validate the configured snapshot send rate.
		uint16_t ResolveSnapshotHz(uint16_t tickHz) const;

		/// Receive pending datagrams and dispatch them to protocol handlers.
		/// TG.3 — quand le mode `split-receive` est actif, lit depuis le buffer rempli par le
		/// thread réseau (sous mutex) au lieu d'appeler directement `m_transport.Receive`.
		void ProcessIncomingPackets();

		/// TG.3 — boucle exécutée par `m_networkThread` : appelle `m_transport.Receive` en
		/// continu, accumule dans `m_networkIngressQueue` sous mutex, dort brièvement quand
		/// la socket est vide (anti-CPU-spin). Sortie quand `m_networkThreadStopRequested`.
		void NetworkPumpLoop();

		/// Handle one protocol packet coming from a client endpoint.
		/// ETAPE3.1 — point d'entrée unique : ouvre l'enveloppe chiffrée (poignée de main
		/// ou données) puis passe le paquet de jeu en clair à DispatchGamePacket. Un
		/// datagramme en clair n'est accepté que d'un point de terminaison sans session
		/// chiffrée et seulement en mode de chiffrement « optional ».
		void ProcessPacket(const Datagram& datagram);

		/// ETAPE3.1 — traite un paquet du protocole de jeu en clair (déjà déchiffré et
		/// authentifié, ou reçu en clair en mode « optional ») : décode et appelle le
		/// handler correspondant. \p datagram.endpoint identifie l'émetteur.
		void DispatchGamePacket(const Datagram& datagram);

		/// ETAPE3.1 — modes de chiffrement des datagrammes de jeu
		/// (config `gameplay_udp.encryption`).
		enum class UdpEncryptionMode : uint8_t
		{
			/// Clair accepté des points de terminaison sans session chiffrée (build
			/// Windows sans master, outils de test). Un personnage dont la clé est connue
			/// ne peut jamais se connecter en clair (pas de repli vers le clair).
			Optional,
			/// Seuls les datagrammes chiffrés sont acceptés (défaut du shard Linux).
			Required,
		};

		/// ETAPE3.1 — envoie un paquet de jeu à \p endpoint : scellé avec la session
		/// chiffrée du point de terminaison s'il en a une, en clair sinon (mode
		/// « optional » uniquement ; en mode « required » le paquet est abandonné).
		/// Thread-safe (UdpSessionTable).
		/// \return false si le scellement ou l'envoi a échoué.
		/// ETAPE3.4 — un paquet d'un type fiable (IsReliableKind) destiné à un client
		/// connecté passe par son canal fiable (numéroté, renvoyé jusqu'à l'accusé) ;
		/// \return true dès qu'il est confié au canal. Thread tick uniquement.
		bool SendDatagram(const Endpoint& endpoint, std::span<const std::byte> packet);

		/// ETAPE3.1 / ETAPE3.4 — envoi direct (scellé si session), hors canal fiable :
		/// enveloppes Reliable / ReliableAck et paquets non fiables.
		bool SendDatagramRaw(const Endpoint& endpoint, std::span<const std::byte> packet);

		/// ETAPE3.4 — paquet Reliable ou ReliableAck reçu de \p datagram : accusés pris
		/// en compte, messages livrés dans l'ordre puis traités comme des paquets reçus.
		void HandleReliableEnvelope(const Datagram& datagram, engine::server::MessageKind kind);

		/// ETAPE3.4 — à chaque tick : renvois dus et accusés groupés de chaque client ;
		/// un canal en échec (message sans accusé depuis 15 s, file pleine) coupe le client.
		void PumpReliableChannels();

		/// ETAPE3.1 — traite une poignée de main chiffrée (Hello) : retrouve la clé de
		/// session du personnage annoncé (AdmittedCharacterRegistry), refuse un sel déjà
		/// utilisé avec cette clé (rejeu), ouvre le Hello, installe la session pour
		/// \p endpoint puis appelle HandleHello. Admission pas encore arrivée : le
		/// datagramme scellé est mis en attente (DrainPendingHellos le retraite).
		void ProcessSecureHandshake(const Endpoint& endpoint, std::span<const std::byte> datagram);

		/// FIX.2 — met en attente un Hello scellé (\p datagram) dans m_pendingHellos, avec
		/// les bornes de la file (par personnage, par adresse IP, total). Un même Hello
		/// (même sel) déjà en attente n'est pas dupliqué.
		/// \param rejectedWithKey clé admise avec laquelle le Hello vient d'échouer
		///        (reconnexion rapide, nouvelle clé pas encore reçue) ; nullopt si le
		///        personnage n'est pas encore admis.
		/// \return Queued (ajouté), AlreadyQueued (même sel déjà en attente) ou Full.
		/// Appelée sur le thread de tick (comme ProcessSecureHandshake).
		enum class SealedHelloQueueResult : uint8_t { Queued, AlreadyQueued, Full };
		SealedHelloQueueResult QueueSealedHello(const Endpoint& endpoint, const engine::network::UdpHandshakeHeader& header,
			std::span<const std::byte> datagram, uint64_t nowMs,
			const std::optional<engine::network::UdpSessionKey>& rejectedWithKey);

		/// ETAPE3.1 — supprime la session chiffrée de \p endpoint (déconnexion). No-op
		/// si aucune session.
		void DropUdpSession(const Endpoint& endpoint);

		/// ETAPE3.1 — oublie les sessions sans client depuis plus de
		/// kUdpClientIdleTimeoutMs et les sels plus vieux que la durée d'admission.
		/// Appelé avec EvictIdleUdpClients (1 Hz).
		void PruneUdpSessions(uint64_t nowMs);

		/// TA.4 : lit la position de spawn (table characters, écrite par le master) pour
		/// \a characterId via m_characterDbPool. Renvoie true + remplit x/y/z/yawDeg si trouvé.
		/// Renvoie false si pas de pool, DB non configurée, ou personnage absent (le caller
		/// garde alors la position fichier). Corps réel sous ENGINE_HAS_MYSQL (sinon no-op).
		/// TA.4 — charge spawn (position + yaw) depuis `characters` ; TD.5 — récupère aussi
		/// `name` pour le porter dans le SnapshotEntity (plaque de nom des avatars distants).
		/// Renvoie false si pas de pool DB (Windows / DB non configurée) ou si character
		/// introuvable ; dans ce cas les out-params ne sont pas modifiés.
		/// R1-A — récupère aussi `faction` et `class` (out-params) pour alimenter le moteur de
		/// stats (PV à l'enter-world). Vides si la colonne est NULL/absente.
		/// Monde « Royaumes » — récupère aussi `race_str` (migration 0033, \p outRaceId).
		bool LoadSpawnFromDb(uint64_t characterId, float& x, float& y, float& z, float& yawDeg,
		std::string& outName, std::string& outGender, uint32_t& outLevel,
		std::string& outFactionId, std::string& outClassId, std::string& outRaceId);

		/// ETAPE2.1 — écrit l'état complet du personnage en base dans UNE transaction :
		/// position et niveau (characters), progression (character_progress), bourse
		/// (player_wallet), sac (character_inventory), équipement (character_equipment),
		/// et supprime le courrier déjà fusionné (character_mailbox). La base est la
		/// seule source de vérité : plus d'écriture .ini quand un pool DB est présent.
		/// Corps réel sous SHARD_POSITION_DB (même garde que LoadSpawnFromDb).
		/// ETAPE1.2 — résultat d'une écriture de personnage en base.
		enum class CharacterDbSaveResult : uint8_t
		{
			Saved,           ///< Transaction validée.
			SkippedNoDb,     ///< Pas de pool DB (dev sans MySQL / Windows) : rien d'écrit.
			RefusedNotOwner, ///< Ce shard n'est plus le propriétaire du personnage : rien d'écrit.
			Failed,          ///< Erreur SQL : transaction annulée.
			AlreadyApplied,  ///< ETAPE2.4 — opération à deux personnages déjà écrite : rien de refait.
		};

		/// ETAPE1.2 — avant toute écriture, verrouille la ligne `characters` (SELECT … FOR
		/// UPDATE) et vérifie que ce shard en est toujours le propriétaire
		/// (`owner_shard_id` + `owner_generation`, cf. db::CheckCharacterOwnership). Le shard
		/// propriétaire écrit aussi la position de réapparition (`spawn_*`) et le niveau :
		/// le master ne les écrit plus pour un personnage en jeu.
		/// \param yawRadians orientation du personnage (radians), stockée en degrés.
		/// \param ownerGeneration génération reçue du master à l'admission (0 = aucune).
		/// ETAPE5.5 — différentielle : seuls les blocs modifiés depuis le dernier COMMIT
		/// sont réécrits (m_savedBlocks) ; une sauvegarde sans bloc modifié ni courrier,
		/// carte ou restauration à appliquer n'ouvre même pas de transaction.
		CharacterDbSaveResult SaveCharacterToDb(const PersistedCharacterState& state, float yawRadians,
			uint64_t ownerGeneration);

		/// ETAPE2.2 — une tentative de SaveCharacterToDb (qui rejoue jusqu'à 3 fois en cas
		/// d'interblocage). \param outConnected vrai si une connexion a été obtenue.
		/// \param blocks ETAPE5.5 : blocs à écrire (masque de SaveBlock).
		CharacterDbSaveResult SaveCharacterToDbOnce(const PersistedCharacterState& state, float yawRadians,
			uint64_t ownerGeneration, uint32_t blocks, bool& outConnected);

		/// ETAPE2.4 — écrit l'état d'UN personnage dans une transaction déjà ouverte par
		/// l'appelant (contrôle de propriété compris). Ne valide ni n'annule : l'appelant
		/// fait COMMIT si Saved, ROLLBACK sinon. Corps sous SHARD_POSITION_DB.
		/// \param blocks ETAPE5.5 : blocs à écrire (SaveBlock) ; le contrôle de propriété, le
		///        courrier réclamé, la restauration et la carte sont toujours traités.
		CharacterDbSaveResult WriteCharacterStateInTx(MYSQL* mysql, db::SqlPreparedStatementCache* cache,
			const PersistedCharacterState& state, float yawRadians, uint64_t ownerGeneration,
			uint32_t blocks = kSaveBlocksAll) const;

		/// ETAPE2.4 — opération à deux personnages (échange, transfert) : enregistre
		/// \p operationId dans `character_operations` puis écrit les deux états, le tout
		/// dans UNE transaction. Identifiant déjà présent → AlreadyApplied, rien n'est
		/// réécrit. Les lignes sont verrouillées par identifiant croissant.
		CharacterDbSaveResult SaveCharacterPairToDb(
			const PersistedCharacterState& first, float firstYawRadians, uint64_t firstOwnerGeneration,
			const PersistedCharacterState& second, float secondYawRadians, uint64_t secondOwnerGeneration,
			std::string_view kind, std::string_view operationId);

		/// ETAPE2.4 — une tentative de SaveCharacterPairToDb (qui rejoue jusqu'à 3 fois,
		/// avec le MÊME identifiant d'opération). \param outConnected connexion obtenue.
		CharacterDbSaveResult SaveCharacterPairToDbOnce(
			const PersistedCharacterState& first, float firstYawRadians, uint64_t firstOwnerGeneration,
			const PersistedCharacterState& second, float secondYawRadians, uint64_t secondOwnerGeneration,
			std::string_view kind, std::string_view operationId, bool& outConnected);

		/// ETAPE2.1 — ce que la base connaît d'un personnage.
		enum class CharacterDbLoadResult : uint8_t
		{
			NotFound,   ///< Rien en base (ou pas de pool) : fichier .ini ou valeurs par défaut.
			WalletOnly, ///< Sauvé avant ETAPE2.1 : bourse, sac, équipement en base, le reste dans le .ini.
			Full,       ///< Ligne character_progress présente : la base contient tout, le .ini est ignoré.
			Error,      ///< Base configurée mais illisible : ne rien charger (Hello refusé).
		};

		/// ETAPE2.7 — tout ce que le Hello lit en base pour un personnage.
		struct LoadedCharacterData
		{
			CharacterDbLoadResult dbLoad = CharacterDbLoadResult::NotFound;
			PersistedCharacterState dbState{};
			bool spawnLoaded = false; ///< ligne characters lue (position, nom, niveau…)
			float spawnX = 0.0f;
			float spawnY = 0.0f;
			float spawnZ = 0.0f;
			float spawnYawDeg = 0.0f;
			std::string name;
			std::string gender;
			uint32_t level = 1u;
			std::string factionId;
			std::string classId;
			std::string raceId;
			/// Lore v1.0.114 — progression d'exploration lue en base (LoadDiscoveryFromDb).
			bool discoveryLoaded = false;   ///< false : base absente ou tables illisibles
			std::vector<std::string> visitedGraveyards;
			std::vector<std::string> discoveredSecretPlaces;
			bool pilgrimExploitUnlocked = false;
			/// v1.0.148 — codes de tous les exploits débloqués (exploits de défi annoncés une fois).
			std::vector<std::string> unlockedExploitCodes;
		};

		/// Lore v1.0.114 — lit les cimetières visités, les lieux secrets découverts et
		/// l'état de l'exploit du pèlerin (tables de la migration 0086). Thread-safe (pool
		/// seulement) : appelée par LoadCharacterForHello. \return false si la base est
		/// absente ou les tables illisibles (suivi désactivé, sans refuser le Hello).
		bool LoadDiscoveryFromDb(uint64_t characterKey, LoadedCharacterData& data);

		/// ETAPE2.7 — Hello en attente de sa lecture en base (thread de la file).
		struct PendingCharacterLoad
		{
			Endpoint endpoint{};
			uint64_t helloNonce = 0;
		};

		/// ETAPE2.7 — lit l'état et la ligne `characters` d'un personnage. Thread-safe
		/// (pool seulement) : exécutée sur le thread du personnage dans la file de
		/// sauvegarde, donc après ses écritures en attente.
		LoadedCharacterData LoadCharacterForHello(uint64_t characterKey);

		/// ETAPE2.7 — reprend, dans le tick, les Hello dont la lecture est terminée.
		void DrainCompletedCharacterLoads();

		/// ETAPE2.7 — seconde moitié du Hello : crée le joueur à partir de \p loaded
		/// (refus si la lecture a échoué). Tick uniquement.
		void FinishHello(const Endpoint& endpoint, uint64_t helloNonce, LoadedCharacterData& loaded);

		/// ETAPE2.1 — recharge l'état du personnage depuis la base dans \p state :
		/// progression (si présente), bourse + sac + équipement (si la bourse existe),
		/// et ajoute le courrier en attente (mailboxGold / mailboxItems /
		/// mailboxClaimedIds). Les champs absents de la base ne sont pas touchés.
		CharacterDbLoadResult LoadCharacterFromDb(uint64_t characterKey, PersistedCharacterState& state);

		/// Accept a new client or refresh an existing handshake.
		/// Phase 3.7.5 — \p helloNonce élargi à uint64 (character_id complet).
		/// ETAPE3.1 — \p authenticatedBySession : vrai si le Hello est arrivé dans une
		/// poignée de main chiffrée et authentifiée. Un Hello en clair (false) est refusé
		/// pour un personnage dont le registre connaît une clé de session : pas de repli
		/// vers le clair.
		void HandleHello(const Endpoint& endpoint, uint64_t helloNonce, bool authenticatedBySession);

		/// TA.3 — Retraite les Hellos en attente d'admission. Appelé au début de chaque
		/// TickOnce : pour chaque entrée du buffer, si le registry indique maintenant
		/// l'admission, on rappelle HandleHello (l'admission ayant été poussée entre temps
		/// par le master via kOpcodeMasterToShardAdmitCharacter). Entrées expirées (TTL)
		/// supprimées silencieusement.
		void DrainPendingHellos();

		/// TA.3 — Évince les clients dont la dernière activité UDP date de plus de
		/// kUdpClientIdleTimeoutMs. Le UDP est sans connexion : un client qui ferme son
		/// process ne génère aucun FIN, donc sans timeout actif son `ConnectedClient` resterait
		/// dans `m_clients` et sa position continuerait d'être broadcastée aux autres
		/// (avatars / nameplates fantômes). Appelé périodiquement dans TickOnce.
		void EvictIdleUdpClients();

		/// Record the last input sequence for a connected client.
		/// ETAPE3.3 — applique une commande de mouvement : contrôle d'identité, mur du
		/// monde généré, règles de mouvement partagées (ApplyMoveCommand) ; position
		/// officielle = position du client si elle est atteignable, sinon point le plus
		/// proche + MoveCorrection. Commandes d'une autre époque : ignorées.
		void HandleInput(const Endpoint& endpoint, const InputMessage& input);

		/// ETAPE3.3 — envoie la position officielle de \p client pour la commande
		/// \p inputSequence (au plus une toutes les kMoveCorrectionIntervalMs).
		void SendMoveCorrection(ConnectedClient& client, uint32_t inputSequence);

		/// ETAPE3.3 — repose l'état de mouvement officiel sur la position courante du
		/// client et ouvre une nouvelle époque (avant un ForcePosition).
		void ResetClientMovement(ConnectedClient& client);

		/// ETAPE3.3 — recalcule ConnectedClient::maxMoveSpeed depuis les stats dérivées
		/// (classe, équipement, auras). Sans stats : valeur par défaut.
		void RefreshMaxMoveSpeed(ConnectedClient& client);

		/// ETAPE3.3 — intervalle minimal entre deux MoveCorrection pour un client (ms).
		static constexpr uint64_t kMoveCorrectionIntervalMs = 100u;
		/// Départ propre du client (message Goodbye) : éviction immédiate de l'entité au lieu
		/// d'attendre le timeout d'inactivité. Évite l'avatar « fantôme » (cf. CODEBASE_MAP §60).
		void HandleGoodbye(const Endpoint& endpoint, uint32_t clientId);

		/// Advance one authoritative server tick.
		void TickOnce();

		/// Run the placeholder simulation step for the current tick.
		void Simulate();

		/// Load the data-driven spawners and prepare their runtime state.
		bool InitSpawners();

		/// Resolve the autosave cadence required by the persistence ticket.
		uint32_t ResolveCharacterAutosaveIntervalTicks() const;

		/// ETAPE2.3 — sauve, à chaque tick, les personnages dont c'est le tour (IsCharacterAutosaveDue) :
		/// une fois par période chacun, charge répartie sur la période.
		void MaybeAutosaveCharacters();

		/// ETAPE2.5 — révèle la carte autour de chaque joueur (monde en cellules
		/// uniquement ; recalcul seulement quand le joueur change de case de 125 m).
		void UpdateMapDiscovery();

		/// Lore v1.0.114 — construit m_discoveryCatalog : cimetières identifiés (`gy=`)
		/// des Royaumes depuis m_respawnPoints, lieux secrets de secret_places.json des
		/// deux cartes. À appeler après InitRespawnPoints. Effet de bord : lecture disque.
		void InitDiscoveryCatalog();
		/// Lore v1.0.114 — observe la position d'un joueur VIVANT du monde en cellules
		/// (cimetières dans 15 m, lieux secrets dans leur rayon) et notifie les nouveautés.
		/// Appelée dans la tranche de UpdateMapDiscovery (4 Hz par joueur).
		void UpdateDiscoveryProgress(ConnectedClient& client);
		/// Lore v1.0.114 — envoie au SEUL \p client les événements \p events
		/// (DiscoveryEvent, kind 106) et journalise un exploit débloqué.
		void SendDiscoveryEvents(const ConnectedClient& client, const DiscoveryEvents& events);
		/// Lore v1.0.114 — envoie au SEUL \p client son état complet (DiscoveryState,
		/// kind 105) : compteur de cimetières et lieux secrets qu'il a découverts.
		void SendDiscoveryState(const ConnectedClient& client);

		/// Persist one connected character to the current runtime store.
		/// ETAPE2.2 — avec une base, dépose un instantané dans m_characterSaveQueue
		/// (écriture hors du tick) ; sans file ou file pleine, écrit immédiatement.
		void SaveConnectedClient(const ConnectedClient& client, std::string_view reason);

		/// ETAPE2.6 — enregistre un instantané complet et daté du personnage
		/// (character_snapshots, 20 gardés par personnage), après sa sauvegarde de
		/// départ (même thread de la file : l'ordre est garanti). Sans base : rien.
		/// \param reason motif (« logout », « shutdown »…), tronqué à 32 caractères.
		void RecordCharacterSnapshot(const ConnectedClient& client, std::string_view reason);

		/// ETAPE2.4 — instantané de l'état persistant d'un joueur connecté.
		PersistedCharacterState BuildPersistedCharacterState(const ConnectedClient& client) const;

		/// ETAPE2.4 — sauve deux joueurs modifiés par la même opération (échange,
		/// transfert) dans une transaction, immédiatement (hors file, après avoir
		/// laissé finir leurs sauvegardes en attente). Sans base : deux fichiers .ini.
		/// \param kind type d'opération (« trade », « wallet_transfer »).
		void SaveCharacterPair(const ConnectedClient& first, const ConnectedClient& second, std::string_view kind);

		/// ETAPE2.2 — écrit un instantané (base, ou fichier .ini sans base) et journalise.
		/// Thread-safe avec une base : appelée depuis le tick ou un thread de la file.
		/// \param yawRadians orientation (radians) ; \param ownerGeneration verrou 1.2.
		void PersistCharacterState(const PersistedCharacterState& state, float yawRadians,
			uint64_t ownerGeneration, uint32_t clientId, std::string_view reason);

		/// Load the authoritative loot table data required by the ticket.
		bool InitLootTables();

		/// Validation v12 (wire v13) — charge `respawn/respawn_points.txt`
		/// (cimetières/auberges par zone). NON bloquant : fichier absent =
		/// aucun point, le respawn retombe sur le point d'entrée en monde.
		void InitRespawnPoints();

		/// Load the data-driven quest definitions required by M15.1.
		bool InitQuests();

		/// Load the data-driven dynamic event definitions required by M15.3.
		bool InitDynamicEvents();

		/// Refresh spawner activation, despawn inactive mobs and process respawns.
		void UpdateSpawners();

		/// Advance event triggers, phases, rewards and notifications.
		void UpdateDynamicEvents();

		/// Update the mob AI state machine at a reduced fixed cadence.
		void UpdateMobAi();

		/// Advance one mob through the authoritative AI state machine.
		void UpdateMobAi(MobEntity& mob);
		/// Monde vivant — IA d'un PNJ d'ambiance : routine du spawner (tournée,
		/// ronde, poste, errance), pause face à un joueur proche (dialogue),
		/// retour au logis hors horaire. Appelée à la cadence de l'IA des mobs.
		void UpdateAmbientMob(MobEntity& mob);
		/// Monde vivant — heure de jeu courante [0,24) calculée comme le master
		/// (formule pure WorldClock, clés game.worldclock.*).
		float CurrentWorldHour() const;
		/// Définition de routine du spawner propriétaire du mob (nullptr si aucun).
		const ambient::RoutineDefinition* FindMobRoutine(const MobEntity& mob) const;

		/// ETAPE4.4 — agenda de métier du PNJ (spawner à `agenda`), nullptr sinon.
		const ambient::AgendaDefinition* FindMobAgenda(const MobEntity& mob) const;

		/// ETAPE4.4 — un pas de vie d'un PNJ à agenda : va au point de son créneau
		/// (flânerie comprise) ; la nuit, rentre chez lui puis est retiré
		/// (scheduleRetired). Appelée par UpdateAmbientMob (thread de tick).
		void UpdateAgendaMob(MobEntity& mob, const ambient::AgendaDefinition& agenda);

		/// ETAPE4.4 — vitesse de marche des mobs d'un spawner (archétype, sinon défaut) :
		/// la même pour l'apparition et pour l'agenda.
		float ResolveSpawnerMobSpeed(const SpawnerRuntimeState& spawner) const;

		/// ETAPE4.4 — état d'agenda du PNJ de l'emplacement \p slotIndex à l'instant de
		/// jeu \p gameSeconds (indoors = dort chez lui : pas d'apparition).
		ambient::AgendaState EvaluateSpawnerAgenda(const SpawnerRuntimeState& spawner, uint32_t slotIndex,
			double gameSeconds) const;

		/// ETAPE4.4 — secondes de jeu courantes (horloge monde) et rythme de l'horloge
		/// (secondes de jeu par seconde réelle, 24 pour un jour de jeu en une heure).
		double CurrentGameSeconds() const;
		double GameSecondsPerRealSecond() const;

		/// Conditions lunaires (décision du propriétaire du 12/12/2026) — phase courante du
		/// cycle des portes (0 nouvelle lune … 4 pleine lune … 7 dernier croissant), calculée
		/// comme le master (LunarCalendar sur l'horloge monde, clés game.worldclock.*). Les
		/// réglages d'horloge faits à chaud au master (/settime, /timescale, /pausetime) ne
		/// sont pas vus par le shard, comme pour les horaires des PNJ.
		uint8_t CurrentLunarCyclePhase() const;

		/// Return true when at least one player is close enough to activate the spawner.
		bool IsSpawnerActivatedByPlayers(const SpawnerRuntimeState& spawner) const;

		/// ETAPE4.1 — vrai si un joueur connecté (état répliqué, même carte) se trouve
		/// à moins de \p radiusMeters (distance horizontale) du mob. Rayon ≤ 0 : vrai
		/// (sommeil désactivé). Coût O(joueurs) : appelé une fois par seconde par mob.
		bool IsPlayerNearMob(const MobEntity& mob, float radiusMeters) const;

		/// Return true when one living spawned mob is still in combat.
		bool SpawnerHasCombat(const SpawnerRuntimeState& spawner) const;

		/// Spawn one authoritative mob for the requested spawner slot.
		bool SpawnMobFromSpawner(SpawnerRuntimeState& spawner, uint32_t slotIndex);

		/// ADM.6 — fait apparaître un mob de l'archétype \p archetypeId en (x, y, z),
		/// hors de tout spawner (commande /npc add). Il garde sa position comme poste
		/// (laisse de 40 m) et n'est jamais remplacé à sa mort.
		/// \return l'identifiant d'entité, 0 si l'archétype est inconnu ou la grille
		///         indisponible. Thread de tick.
		EntityId SpawnGmMob(uint32_t archetypeId, uint32_t zoneId, float x, float y, float z);

		/// ADM.6 — retire un mob quelle que soit son origine (spawner : réapparition
		/// programmée ; événement dynamique ; apparu par un MJ). \return false si absent.
		bool RemoveMobByGm(EntityId entityId);

		/// Despawn one authoritative mob and optionally arm its respawn timer.
		bool DespawnSpawnerMob(SpawnerRuntimeState& spawner, uint32_t slotIndex, std::string_view reason, bool scheduleRespawn);

		/// Schedule the next activation tick for one dynamic event.
		void ScheduleDynamicEventTrigger(DynamicEventState& eventState, bool fromCooldown);

		/// Start one dynamic event and spawn its first phase.
		bool StartDynamicEvent(DynamicEventState& eventState);

		/// Spawn the currently active phase mobs for one dynamic event.
		bool SpawnDynamicEventPhase(DynamicEventState& eventState);

		/// Spawn one authoritative mob for one dynamic event phase.
		bool SpawnMobForDynamicEvent(
			DynamicEventState& eventState,
			uint32_t phaseIndex,
			const DynamicEventSpawnDefinition& spawnDefinition,
			uint32_t spawnOrdinal);

		/// Despawn one authoritative mob currently owned by a dynamic event.
		bool DespawnDynamicEventMob(DynamicEventState& eventState, EntityId entityId, std::string_view reason);

		/// Advance one event to the next phase or finish it when every phase completed.
		bool AdvanceDynamicEventPhase(DynamicEventState& eventState);

		/// Complete one dynamic event and grant rewards to recorded participants.
		void CompleteDynamicEvent(DynamicEventState& eventState);

		/// Record one player as participant of the given dynamic event.
		void AddDynamicEventParticipant(DynamicEventState& eventState, const ConnectedClient& client);

		/// Return true when at least one active player is present in the requested zone.
		bool HasPlayersInZone(uint32_t zoneId) const;

		/// Return the number of server ticks between two AI updates.
		uint32_t ResolveMobAiIntervalTicks() const;

		/// Build and send empty snapshots according to the snapshot cadence.
		void MaybeSendSnapshots();

		/// Update the client's grid cell and recompute its interest set if needed.
		void UpdateClientInterest(ConnectedClient& client);

		/// Validate and apply a server-authoritative zone transition when a player enters a transition volume.
		void MaybeApplyZoneTransition(ConnectedClient& client);

		/// Seconde carte (Les Enfers) — après chaque position acceptée : si le joueur,
		/// vivant et armé, est dans le rayon d'un portail relié, il est transféré sur
		/// l'autre carte (TransferToMap). No-op hors monde en cellules.
		void MaybeApplyPortal(ConnectedClient& client);
		/// Lore v1.0.141 (Camp de l'Oracle) — après chaque position acceptée : si le joueur,
		/// vivant et armé, est dans le rayon d'un passage conditionnel (world/<monde>/
		/// passages.json), il est replacé au point d'arrivée quand ses quêtes et son groupe
		/// remplissent les conditions (téléport sur la même carte : ForcePosition), sinon le
		/// refus est signalé une fois par message système. No-op hors monde en cellules.
		void MaybeApplyDoorPassage(ConnectedClient& client);

		// ---- Boîte à outils (07/12/2026) — objets à deux états et rencontres (ServerAppMechanisms.cpp)
		/// Charge les objets à deux états (world/<carte>/mechanisms.json) et les rencontres
		/// (encounters/encounters.json). Absents = aucun (non bloquant) ; invalides = refus du
		/// démarrage. À appeler après le chargement des passages (contrôle des mécanismes exigés).
		bool InitMechanisms();
		/// Boîte à outils (10/12/2026) — charge les murs invisibles (world/<carte>/blockers.json).
		/// Absents = aucun (non bloquant) ; invalides = refus du démarrage.
		bool InitWorldBlockers();
		/// Vrai si \p passage n'exige aucun mécanisme, ou si celui qu'il exige est ouvert dans la
		/// portée de \p client (son exemplaire, sinon le monde).
		bool MechanismAllows(const ConnectedClient& client, const DoorPassage& passage) const;
		/// TalkRequest « mechanism:<id> » : \p client actionne le mécanisme \p mechanismId de sa
		/// carte s'il est vivant et à portée. Diffuse le changement (ApplyMechanismChange).
		void HandleMechanismUse(ConnectedClient& client, std::string_view mechanismId);
		/// Applique un changement d'état dans la portée \p instanceId (0 = monde) de la carte
		/// \p map : diffusion aux joueurs présents, messages d'ouverture, événements signalés à
		/// l'exemplaire, butin des coffres. \param actor joueur à l'origine (peut être nul).
		void ApplyMechanismChange(uint32_t instanceId, engine::world::cells::CellMap map,
			const MechanismChange& change, ConnectedClient* actor);
		/// Envoie à \p client l'état complet des mécanismes de sa portée (MechanismState 111).
		void SendMechanismSnapshot(ConnectedClient& client);
		/// À chaque tick : remise à zéro des mécanismes du monde, état complet aux joueurs qui
		/// changent de portée, zones de déclenchement. \param nowMs horloge monotone (ms).
		void TickMechanisms(uint64_t nowMs);
		/// Message système à tous les joueurs de l'exemplaire \p instanceId (sans effet si vide).
		void NoticeInstance(uint32_t instanceId, std::string_view text);

		// ---- Butin des gros coffres (08/12/2026) — tirage besoin / envie / passe
		// (ServerAppLootRolls.cpp ; règle : src/shardd/loot/LootRolls.h)
		/// Donne le butin du coffre \p def ouvert dans l'exemplaire \p instanceId. Petit
		/// coffre, ou un seul joueur vivant présent : à chacun son propre butin, sans
		/// question. Gros coffre (MechanismDef::lootRoll) à plusieurs : un tirage par objet,
		/// proposé à chaque joueur vivant présent (LootRollOffer 113).
		void DistributeInstanceChestLoot(uint32_t instanceId, const MechanismDef& def);
		/// Réponse d'un joueur à un tirage (TalkRequest « lootroll:<tirage>:<choix> »).
		void HandleLootRollChoice(ConnectedClient& client, std::string_view afterPrefix);
		/// À chaque tick : fait passer les joueurs partis, résout les tirages complets ou
		/// échus, crédite le gagnant et prévient les participants (LootRollResult 114).
		void TickLootRolls(uint64_t nowMs);
		/// Nom affiché de l'objet \p itemId (catalogue du shard), ou « objet <id> ».
		std::string LootItemName(uint32_t itemId) const;
		/// Prépare les rencontres (boss à phases, groupes liés) des mobs posés dans l'exemplaire.
		void SetupInstanceEncounters(uint32_t instanceId);
		/// Oublie les rencontres et les états de mécanismes de l'exemplaire détruit.
		void DestroyInstanceEncounters(uint32_t instanceId);
		/// Pose un mob de rencontre (renfort, mort relevé) dans l'exemplaire, enregistré comme
		/// mob d'exemplaire. \return son entité, 0 si l'archétype est inconnu.
		EntityId SpawnEncounterMob(uint32_t instanceId, uint32_t archetypeId, float x, float y, float z);
		/// Fait avancer les rencontres en cours : renforts, bouclier, annonces, événements.
		void TickEncounters(uint64_t nowMs);

		// ---- v1.0.146 — cartes instanciées (ServerAppInstances.cpp) -------------------------
		/// Charge les modèles (world/instances/instance_templates.json) et leurs arrivées générées
		/// (world/<carte>/instance_entries.json). Absents = aucun modèle (non bloquant) ;
		/// invalides = refus du démarrage, comme les passages. Appelé par InitCellWorld.
		bool InitInstances();
		/// Spawner d'une carte de modèles (carte des Intérieurs) : rangé avec le modèle dont
		/// l'arrivée est la plus proche (≤ kInstanceSpawnerReachM) pour être recopié dans
		/// chaque exemplaire, jamais posé dans la carte du modèle. \return vrai s'il est pris
		/// en charge ici (InitSpawners ne le pose pas).
		bool TakeInstanceTemplateSpawner(const SpawnerDefinition& definition);
		/// Passage `to_instance` franchi : exemplaire du groupe (créé au premier joueur, avec
		/// ses mobs), point de retour = arrivée du passage. Refus (complet, terminé, modèle
		/// inconnu) : message système, le joueur reste devant la porte.
		void EnterInstanceThroughPassage(ConnectedClient& client, const DoorPassage& passage);
		/// Place \p client dans l'exemplaire \p instanceId au point (x, y, z) de la carte du
		/// modèle : retrait de l'ancienne grille, zone de l'exemplaire, ZoneChange (zone du
		/// modèle côté client) puis ForcePosition. Le point de réapparition devient l'arrivée.
		bool PlaceClientInInstance(ConnectedClient& client, uint32_t instanceId, const InstanceTemplate& tpl,
			float x, float y, float z, const char* reason);
		/// Sortie (porte, renvoi en fin d'exemplaire) : retour au point mémorisé devant la
		/// porte (TransferToMap, qui retire le joueur de l'exemplaire).
		void ReturnFromInstance(ConnectedClient& client, const char* reason);
		/// Bilan de sortie d'un exemplaire (appelé par TransferToMap et la déconnexion) :
		/// l'annuaire retire le joueur, les champs instance* sont remis à zéro.
		void DetachFromInstance(ConnectedClient& client);
		/// Boîte à outils (06/12/2026) — envoie à \p client le décompte des objectifs de
		/// l'exemplaire où il se trouve (InstanceProgress 110 : libellés, avancement, issue).
		/// Sans effet si le joueur n'est dans aucun exemplaire ou si le modèle n'a pas d'objectif.
		void SendInstanceProgress(ConnectedClient& client);
		/// Déconnexion dans un exemplaire : mémorise l'exemplaire et la position (retour
		/// à la reconnexion si l'exemplaire vit encore, décision I3 a), puis DetachFromInstance.
		void OnInstanceClientDisconnect(ConnectedClient& client);
		/// Entrée en monde : le personnage était dans un exemplaire encore en cours → il y
		/// revient à sa position ; sinon il reste devant la porte (position sauvegardée).
		void MaybeRejoinInstanceAtLogin(ConnectedClient& client);
		/// Pose les mobs du modèle dans l'exemplaire (copie des spawners, sans réapparition).
		void SpawnInstanceMobs(uint32_t instanceId, const std::string& templateId);
		/// Exemplaire détruit : ses mobs et sa grille d'intérêt disparaissent.
		void DestroyInstanceContent(uint32_t instanceId);
		/// À chaque tick : morts des mobs d'exemplaire (événements « kill:<archétype> »),
		/// puis InstanceDirectory::Tick (annonces d'issue, renvois 15 s après, destructions).
		void TickInstances();
		/// Entrée dans un exemplaire joué sur ce shard (porte locale, renvoi du master faute de
		/// shard d'instances, arrivée par transfert). \param sourceShardId shard d'origine
		/// (0 = ce shard). \return false si refus (message système déjà envoyé).
		/// \param difficulty lot 5 : indice de difficulté demandé (sert à l'ouverture seulement).
		bool EnterInstanceLocal(ConnectedClient& client, const InstanceTemplate& tpl, uint64_t groupKey,
			engine::world::cells::CellMap returnMap, float rx, float ry, float rz, uint32_t sourceShardId,
			uint8_t difficulty = 0);
		/// Lot 5 (10/12/2026) — modèle et difficulté d'un identifiant transporté entre shards
		/// ("salle_echos@heroic"). \return nullptr si le modèle est inconnu.
		const InstanceTemplate* ResolveInstanceWireId(std::string_view wireId, uint8_t& outDifficulty) const;
		/// Lot 5 — applique à \p mob (créature attaquable d'un exemplaire) les coefficients
		/// de vie, de dégâts et d'expérience de la difficulté de son exemplaire. Sans effet
		/// hors exemplaire, en difficulté normale, ou sur un PNJ d'ambiance.
		void ApplyInstanceDifficultyToMob(MobEntity& mob) const;
		/// Lot 5 — réponse à « /difficulte [normale|héroïque|mythique] » (cible de dialogue
		/// kDifficultyTalkPrefix) : fixe la difficulté des prochains lieux ouverts par ce
		/// joueur ; sans argument, rappelle la difficulté en cours.
		void HandleDifficultyChoice(ConnectedClient& client, std::string_view argument);
		/// Dépose la demande de retour de \p client vers son shard d'origine (opcode 218).
		void QueueInstanceReturn(ConnectedClient& client);
		/// Traite les arrivées et renvois reçus du master (au tick).
		void ProcessInstanceArrivals();
		/// Arrivée par transfert attendue pour \p client : il entre dans l'exemplaire (ou est
		/// renvoyé à son shard d'origine). \return vrai si une arrivée était attendue.
		bool MaybeApplyInstanceArrival(ConnectedClient& client);

		// ---- Lot 3.4 — groupes tenus par le master (ServerAppGroups.cpp) ---------------------
		/// Vrai quand le shard est relié au master : les commandes de groupe lui sont transmises
		/// et PartySystem n'est plus qu'un miroir de ses groupes.
		bool MasterGroupsActive() const;
		/// Transmet une commande de groupe de \p client au master.
		void ForwardGroupCommand(const ConnectedClient& client, engine::network::GroupCommandOp op,
			std::string_view targetName = {}, uint8_t lootMode = 0);
		/// Applique les états et avis reçus du master (au tick), puis prépare les statistiques.
		void ProcessGroupInbox();
		/// Reconstruit le miroir local du groupe \p groupId et l'envoie aux membres présents.
		void RebuildGroupMirror(uint32_t groupId);
		/// Entrée en jeu : le groupe connu du personnage est reconstruit avec lui.
		void RefreshGroupMirrorFor(const ConnectedClient& client);
		/// Identifiant client affiché pour un membre distant (bit de poids fort à 1).
		static uint32_t RemotePartyClientId(uint64_t characterId)
		{
			return 0x8000'0000u | static_cast<uint32_t>(characterId & 0x7FFF'FFFFu);
		}
		/// Groupe de \p client pour une porte de carte instanciée : clé d'exemplaire et
		/// taille. Un groupe dont des membres sont déjà partis vers le shard d'instances (leur
		/// départ les retire du groupe local) garde sa clé et compte ces membres, même si le
		/// groupe local a été dissous entre-temps (décision I1 a).
		uint64_t InstanceGroupOf(const ConnectedClient& client, uint32_t& outGroupSize);

		/// v1.0.125 — bateaux des lignes maritimes : horaire (m_boatFleet, vitesse
		/// `boats.speed_mps`, défaut 8 m/s) et identifiants d'entité répliquée, une fois les
		/// lignes chargées (InitCellWorld). No-op sans ligne à bateaux.
		void InitBoats();
		/// v1.0.125 — à chaque tick : avance l'horloge des bateaux, met leur pose à jour dans
		/// la grille d'intérêt de leur carte, recale les passagers (repère du bateau → monde)
		/// et, au départ d'un quai, fait payer l'étape (sinon débarque le passager au ponton).
		void TickBoats();
		/// v1.0.125 — BoatBoardRequest : embarquer (bateau à quai, joueur vivant à
		/// BoatFleet::kBoardRadiusM au plus) ou débarquer (bateau à quai). Refus : message système.
		void HandleBoatBoardRequest(const Endpoint& endpoint, const BoatBoardRequestMessage& request);
		/// v1.0.125 — index BoatFleet du bateau d'entité \p entityId, -1 si ce n'en est pas un.
		int32_t FindBoatByEntityId(EntityId entityId) const;
		/// v1.0.125 — envoie BoatAboard (position dans le repère du bateau, époque courante).
		void EmitBoatAboard(ConnectedClient& client);
		/// v1.0.125 — débarque \p client au ponton de l'escale \p stop de la ligne du bateau
		/// (position imposée, nouvelle époque, ForcePosition). \p notice : message système (vide = aucun).
		void DisembarkAtPonton(ConnectedClient& client, size_t stop, std::string_view notice);
		/// v1.0.125 — position monde du passager recalculée depuis sa position sur le pont et
		/// la pose courante de son bateau (position*, vitesse, cap). Sans effet à terre.
		void UpdatePassengerWorldPosition(ConnectedClient& client);

		/// v1.0.123 — charge les masques de lave des cellules des Enfers
		/// (zones/enfers_*/lava_mask.lvmk ; absents = pas de lave). Non bloquant.
		void InitLavaHazard();

		/// v1.0.123 — lave des Enfers, à chaque tick : un joueur vivant (hors MJ
		/// invincible) qui reste 3 s dans la lave meurt (événement de combat sans
		/// attaquant, message système). Décision du 15/11/2026, LORE_BD §16.49.
		void TickLava();

		/// v1.0.148 — chutes des joueurs, à chaque tick (décision du propriétaire du
		/// 06/12/2026, LORE_BD §16.74) : une chute de plus de 10 m qui finit sur la terre
		/// inflige des dégâts (mortelle vers 27 m), l'eau amortit toute chute ; une chute
		/// partie du plongeoir de Magistrya et finie dans le lac débloque l'exploit secret
		/// du défi (jump_challenges.json). MJ en vol, à bord d'un bateau ou mort : ignoré.
		void TickFalls();

		/// v1.0.148 — débloque l'exploit de défi \p code (titre \p title) pour \p client :
		/// annonce (DiscoveryEvent ExploitUnlocked), ajout à la session, sauvegarde. Sans
		/// effet si déjà débloqué ou si la progression n'est pas suivie (base absente).
		void GrantChallengeExploit(ConnectedClient& client, const std::string& code, const std::string& title);

		/// Seconde carte (Les Enfers) — transfère le joueur sur la carte \p map au point
		/// GLOBAL (x, z) de cette carte : retrait de la grille d'intérêt de l'ancienne
		/// carte, zone = cellule d'arrivée, sauvegarde, ZoneChange puis ForcePosition
		/// (nouvelle époque de mouvement, hauteur reprise du client comme un téléport
		/// MJ : \p y est indicatif), trace anti-triche remise à zéro, portails désarmés.
		/// Le point de réapparition de repli devient le point d'arrivée (même carte).
		/// \param reason court libellé journalisé et passé à la sauvegarde.
		/// \return false (rien changé) si (x, z) n'est pas dans une cellule générée de \p map.
		bool TransferToMap(ConnectedClient& client, engine::world::cells::CellMap map, float x, float y, float z,
			const char* reason);

		/// Seconde carte (Les Enfers) — carte du joueur, déduite de sa zone (cellule
		/// des Royaumes ou des Enfers ; Royaumes par défaut hors cellules).
		/// v1.0.146 : dans un exemplaire, la carte de son modèle (géométrie, passages).
		static engine::world::cells::CellMap ClientCellMap(const ConnectedClient& client);

		/// Seconde carte (Les Enfers) — annonce au client sa zone (cellule, donc carte)
		/// et sa position courante par un ZoneChange (canal fiable, ETAPE3.4 : jamais
		/// perdu, mais il peut arriver après le ForcePosition — le client suit la carte
		/// annoncée dès qu'il la reçoit). Idempotent côté client.
		void SendMapZoneChange(ConnectedClient& client);

		/// Seconde carte (Les Enfers) — PNJ d'ambiance hostile à certaines races : cherche
		/// un joueur de ces races (vivant, même carte, non MJ invisible) dans le rayon
		/// d'agression et l'inscrit dans sa table de menace. \return vrai si le PNJ doit
		/// mener l'IA de combat ce tour-ci (menace, cible, ou retour au poste en cours).
		bool EngageHostileRaces(MobEntity& mob);

		/// Vrai si \p attacker peut infliger des dégâts à \p mob : archétype attaquable,
		/// ou PNJ hostile à la race de l'attaquant (Enfers : riposte contre la Légion).
		bool IsMobAttackableBy(const MobEntity& mob, const ConnectedClient& attacker) const;

		/// CMB-09 / CMB-10 — vrai si \p mob est un PNJ ou un animal paisible pour \p attacker :
		/// il peut le frapper, mais ce n'est pas un ennemi (ni butin, ni expérience, ni zone d'effet).
		bool IsPeacefulTo(const MobEntity& mob, const ConnectedClient& attacker) const;
		/// Réplique d'un PNJ, entendue à 30 m (chat et bulle).
		void NpcSay(const MobEntity& mob, std::string_view text);
		/// Un PNJ paisible vient d'être blessé : avertissement, fuite, ou riposte d'un garde.
		void OnPeacefulNpcHit(MobEntity& mob, const ConnectedClient& attacker);
		/// Décision d'IA d'un PNJ qui fuit ou d'un garde qui se bat. \return faux : rien en cours,
		/// la routine ordinaire s'applique.
		bool UpdateNpcReaction(MobEntity& mob);
		/// \p warning : il accourt et menace sans frapper ; un garde qui se bat déjà ne se calme pas.
		/// \return faux si ce garde ne peut pas quitter son poste (palier d'une ville-tour).
		bool StartGuardFight(MobEntity& guard, const ConnectedClient& attacker, bool warning, std::string_view line);
		void StepGuardFight(MobEntity& guard);
		/// Les gardes proches de \p victim (4 au plus) accourent vers \p attacker, pour le menacer
		/// (\p warning) ou pour l'attaquer. \p theft : ils crient au voleur et non à l'assassin.
		void CallGuards(const MobEntity& victim, const ConnectedClient& attacker, bool warning, bool theft);
		/// Une bête d'élevage vient d'être tuée : l'habitant le plus proche, s'il y en a un, râle,
		/// puis appelle la garde (npc_reaction::RespondToTheft).
		void OnLivestockKilled(const MobEntity& animal, ConnectedClient& thief);
		/// Garde le plus proche de \p mob, à portée d'appel ; nullptr s'il n'y en a pas.
		const MobEntity* FindNearestGuard(const MobEntity& mob) const;
		/// Allure et dégâts de la fiche, après une fuite ou un combat.
		void RestoreNpcPace(MobEntity& mob);

		/// Validate one attack request, apply damage and broadcast the authoritative event.
		void HandleAttackRequest(const Endpoint& endpoint, uint32_t clientId, EntityId targetEntityId);

		/// Combat SP2 — réapparition d'un joueur mort : PV pleins, flag dead
		/// retiré. Wire v13 : téléport au point de réapparition du type demandé
		/// (\p destination, kRespawnDestination*) le plus proche du lieu de
		/// mort ; repli sur le spawn mémorisé à l'admission si la zone n'en
		/// définit aucun. Ignoré si le joueur est vivant.
		void HandleRespawnRequest(const Endpoint& endpoint, uint32_t clientId, uint8_t destination);

		/// Correction SP1 — impose la position serveur courante au client
		/// (cf. MessageKind::ForcePosition). Le mouvement client-autoritaire
		/// reprend ensuite depuis cette position.
		void SendForcePosition(ConnectedClient& client, uint8_t reason);

		/// ETAPE3.3 — envoie (ou renvoie) la position officielle courante dans l'époque de
		/// mouvement COURANTE, sans la réinitialiser (renvoi d'un ForcePosition perdu,
		/// refus hors du monde généré). Met à jour lastForcePositionSentMs si l'envoi part.
		void EmitForcePosition(ConnectedClient& client, uint8_t reason);

		/// Validation v12 — butin AUTOMATIQUE : à la mort d'un mob, crédite
		/// directement l'inventaire du looter (résolu en amont par le mode de
		/// loot du groupe) et pousse InventoryDelta + LootNotify (fenêtre de
		/// butin client). Plus de sac à ramasser au clavier ; si le looter
		/// n'est plus connecté, retombe sur l'ancien SpawnLootBagForMob.
		void AutoLootMobToKiller(const MobEntity& mob, EntityId looterEntityId);
		/// Tire le butin de la source \p sourceId (archétype de mob, ou source d'un coffre)
		/// dans game/data/loot/loot_tables.txt. Effet de bord : consomme m_combatRng.
		std::vector<ItemStack> RollLootSource(uint32_t sourceId);
		/// Crédite \p items à \p looter : inventaire, étapes de quête « collecter », sauvegarde,
		/// delta d'inventaire et fenêtre de butin (LootNotify). Sans effet si \p items est vide.
		/// \param reason étiquette de journal et de sauvegarde (ex. "auto_loot", "chest").
		void CreditLootItems(ConnectedClient& looter, const std::vector<ItemStack>& items, const char* reason);

		/// Validate one pickup request, update the inventory and despawn the bag.
		void HandlePickupRequest(const Endpoint& endpoint, uint32_t clientId, EntityId lootBagEntityId);

		/// Chantier 2 SP-A — équipe l'objet `itemId` (présent au sac) du client. Le
		/// slot et le bonus sont résolus depuis m_itemCatalog (autoritaire). Retire un
		/// exemplaire du sac, replace l'éventuel objet déjà porté dans le sac, met à
		/// jour equipment[slot], persiste, puis pousse EquipmentUpdate + PlayerStats.
		void HandleEquipRequest(const Endpoint& endpoint, uint32_t clientId, uint32_t itemId);

		/// Chantier 2 SP-A — retire l'objet du slot `slot` (1..kEquipSlotCount) et le
		/// renvoie au sac. Persiste puis pousse EquipmentUpdate + PlayerStats.
		void HandleUnequipRequest(const Endpoint& endpoint, uint32_t clientId, uint8_t slot);

		/// Chantier 2 SP-A — pousse au client le snapshot complet de son équipement porté.
		bool SendEquipmentUpdate(const ConnectedClient& receiver);

		/// Loot réel (2026-07-19) — tirage d'une entrée de table de loot
		/// (proba dropChancePct + quantité uniforme [minCount,maxCount]).
		/// \return true si l'entrée droppe (\p outItem rempli).
		bool RollLootEntry(const LootTableEntry& entry, ItemStack& outItem);

		/// Roadmap-3 (2026-07-19) — Ceinture : validation autoritaire du
		/// layout (kind 99) — chaque jeton "item:<id>" doit référencer un
		/// objet POSSÉDÉ et ACTIVABLE (consommable du catalogue ou gâteau),
		/// unicité par slot ; rejet = renvoi de l'état inchangé (kind 100).
		void HandleSetBeltLayout(const Endpoint& endpoint, const SetBeltLayoutMessage& message);

		/// Roadmap-3 — pousse le layout ceinture autoritaire (kind 100).
		/// Retour joueur 2026-07-21 — garantit la ceinture de départ : si le
		/// personnage n'a AUCUNE ceinture (ni portée en Waist, ni en sac),
		/// équipe d'office la « Ceinture usée » (kStarterBeltItemId, 4 slots).
		/// Appelée à l'enter-world AVANT les envois d'état initiaux. Le joueur
		/// reste libre de la retirer ensuite (capacité 0 sans ceinture).
		void EnsureStarterBelt(ConnectedClient& client);

		/// Ceinture v2 : envoie exactement BeltCapacity(client) slots.
		bool SendBeltLayout(const ConnectedClient& client);

		/// Ceinture v2 (2026-07-20) — capacité ACTIVE de la ceinture du joueur :
		/// beltSlots de la ceinture équipée en slot Waist (résolue via
		/// m_itemCatalog, autoritaire), clampée [4..12] ; 0 sans ceinture
		/// équipée (retour joueur 2026-07-21 — la ceinture de départ est
		/// garantie par EnsureStarterBelt, mais reste retirable).
		uint8_t BeltCapacity(const ConnectedClient& client) const;

		/// Roadmap-3 — consomme un objet activable NON-gâteau de la ceinture
		/// (ex. potion 2002) : vérifie slotté + possédé, applique l'effet
		/// (ConsumableEffectLibrary), décrémente la pile (slot vidé si
		/// épuisée), resynchronise inventaire + ceinture + notice.
		void HandleConsumableUse(ConnectedClient& client, uint32_t itemId);

		/// Chantier 2 SP-A — somme des StatBonus de tout l'équipement porté (résolus
		/// via m_itemCatalog). Additionnée aux DerivedStats avant émission (anti-triche).
		engine::items::StatBonus SumEquipmentBonus(const ConnectedClient& client) const;

		/// Chantier 2 SP-A — additionne le bonus d'équipement du client aux stats
		/// dérivées `d` (clamp ≥ 0 ; les champs uint32 passent par int64 pour éviter
		/// tout underflow avec un bonus négatif). Ne lit jamais de valeur client.
		void ApplyEquipmentBonus(const ConnectedClient& client, engine::server::gameplay::DerivedStats& d) const;

		/// Chantier 2 SP-A — recalcule les stats runtime vivantes (combat, ressource
		/// max, PV max) d'un client déjà en monde en tenant compte de l'équipement,
		/// puis clamp les valeurs courantes sur les nouveaux max. Appelée après un
		/// equip/unequip. Sans effet si les tables de stats ou l'identité RPG manquent.
		void RefreshLiveDerivedStats(ConnectedClient& client);

		/// Playtest HUD-08 (19/12/2026) — envoie au seul joueur ses PV courants et max par un
		/// CombatEvent de synchronisation (drapeau « résurrection » : aucune ligne de journal, pas
		/// de remise « en combat »). Le HUD des PV n'est alimenté que par les CombatEvent : sans cet
		/// envoi, un passage de niveau ou un changement d'équipement hors combat laissait l'ancien
		/// maximum affiché (191 au lieu de 233 au niveau 4). Utilisé aussi par la régénération.
		/// \param healAmount playtest FX-01 (20/12/2026) : PV rendus par un soin (potion) ; non nul,
		///        l'événement porte aussi kCombatEventFlagHeal (le client joue le halo de soin).
		void SendPlayerHealthSync(ConnectedClient& client, uint64_t nowMs, uint32_t healAmount = 0u);

		/// Validate one talk request and forward it to the quest runtime.
		void HandleTalkRequest(const Endpoint& endpoint, uint32_t clientId, std::string_view targetId);

		/// Validate one chat send request, apply rate limiting, route by channel, emit relays.
		void HandleChatSend(const Endpoint& endpoint, const ChatSendRequestMessage& request);

		/// Update one mob threat table from an authoritative combat event.
		void UpdateThreatFromCombatEvent(const CombatEventMessage& message);

		/// Spawn one authoritative loot bag from a dead mob using the loaded loot tables.
		void SpawnLootBagForMob(const MobEntity& mob, EntityId ownerEntityId);

		/// Refresh the mob aggro target from the current threat table.
		void RefreshMobAggroTarget(MobEntity& mob);

		/// Move one mob toward a target point and update its replicated transform.
		/// ETAPE4.1 — pas = mob.aiStepSeconds ; \return vrai seulement à l'arrivée.
		bool MoveMobTowards(MobEntity& mob, float targetPositionX, float targetPositionZ);

		/// Playtest 17/12/2026 — repousse le mob hors des obstacles fixes du décor
		/// (m_staticObstacles) après un pas, en glissant vers la cible (\p targetPositionX/Z,
		/// mètres globaux). Sans effet pour une routine à altitude réelle (ville-tour) ou sans
		/// obstacle chargé. Modifie seulement mob.positionMetersX/Z.
		void ResolveMobStaticObstacles(MobEntity& mob, float targetPositionX, float targetPositionZ);

		/// Synchronize one mob position with the zone spatial partition.
		bool UpdateMobSpatialState(MobEntity& mob);

		/// Transition one mob to a new authoritative AI state.
		void SetMobAiState(MobEntity& mob, MobAiState newState);
		/// Playtest MOB-01 (20/12/2026) — l'animal \p mob vient d'être frappé par \p attacker :
		/// il s'enfuit s'il est craintif ou si le joueur a kFleeLevelGap niveaux de plus que lui ;
		/// ses congénères du même groupe (`behavior.pack`) dans le rayon d'entraide viennent
		/// l'aider (menace sur l'attaquant) ou fuient avec lui. Sans effet pour un PNJ d'ambiance.
		void OnMobAttackedByPlayer(MobEntity& mob, const ConnectedClient& attacker);
		/// Met \p mob en fuite devant \p attacker pendant ≈ 6 s (menace effacée).
		void StartMobFlee(MobEntity& mob, const ConnectedClient& attacker);
		/// Un pas de fuite (s'éloigne du joueur fui, sans dépasser 1,6 × la laisse) ; à la fin de
		/// la fuite, regagne son point d'attache. Appelé par UpdateMobAi.
		void StepMobFlee(MobEntity& mob);

		/// Clear one mob threat table and active aggro target.
		void ResetMobThreat(MobEntity& mob);

		/// Combat SP2 — retire une entité de toutes les tables de menace des mobs
		/// (mort ou respawn du joueur) ; les mobs qui la ciblaient repassent en
		/// patrouille au prochain tick d'IA.
		void PurgeThreatForEntity(EntityId entityId);

		/// Combat SP2 — tire un jet uniforme [0,1) sur le RNG combat du serveur.
		/// Les jets sont consommés par AttackResolver (pur) ; le RNG n'est PAS
		/// déterministe (seed random_device au boot) — les tests passent par
		/// ResolveAttackRoll directement.
		float NextCombatRoll01();

		/// Combat SP3 — régénère la ressource secondaire de chaque joueur connecté
		/// (par tick : 5 %/s hors combat, 2 %/s en combat, accumulé en fractionnaire).
		/// Appelée depuis Simulate (main thread du tick monde).
		void RegenerateResources();

		/// Combat SP3 — pousse la ressource courante au casteur (throttle 500 ms,
		/// sauf \p force pour les débits de cast — feedback immédiat).
		void SendResourceUpdate(ConnectedClient& client, bool force);

		/// Combat SP3 — demande de cast d'un sort du kit du profil du joueur.
		/// Valide profil/sort/cooldown/ressource/cible/portée ; instant = résolution
		/// immédiate, sinon cast armé (résolu/annulé par TickActiveCasts).
		void HandleCastRequest(const Endpoint& endpoint, const CastRequestMessage& message);

		/// Grimoire — réassignation des 10 slots de barre d'action (kind 88).
		/// Valide chaque spellId contre le kit du profil + unicité ; applique et
		/// renvoie un ActionBarLayoutUpdate autoritaire. En cas de rejet, renvoie
		/// le layout inchangé (réconciliation silencieuse côté client).
		void HandleSetActionBarLayout(const Endpoint& endpoint, const SetActionBarLayoutMessage& message);

		/// Grimoire — pousse le layout courant du client (enter-world ou ACK).
		/// \return false si l'envoi UDP a échoué.
		bool SendActionBarLayout(const ConnectedClient& client);

		/// SP-B — pousse l'état autoritaire de progression de classe (classId + skills connus)
		/// au client (enter-world ou ACK après choix validé).
		/// \return false si l'envoi UDP a échoué.
		bool SendClassProgression(const ConnectedClient& client);

		/// SP-B — traite un choix de compétence par-classe (kind 91 ChooseClassSkillRequest).
		/// Valide le skill via ClassSkillLibrary, l'unicité par tier et le niveau requis.
		/// En cas de rejet, renvoie l'état inchangé via SendClassProgression.
		void HandleChooseClassSkill(const Endpoint& endpoint, const ChooseClassSkillRequestMessage& message);

		/// Combat SP3 — avance les casts en cours (annulation mort/déplacement,
		/// résolution à l'échéance). Appelée depuis Simulate.
		void TickActiveCasts();

		/// Combat SP3 — tick des auras (DoT/HoT dus, expirations) des joueurs et
		/// des mobs + broadcast AuraUpdate sur changement. Appelée depuis Simulate.
		void TickAuras();

		/// Anniversaires SP3 (2026-07-18) — activation du gâteau \p cakeItemId
		/// (reçue en CastRequest "item:<id>") : vérifie slotté + possédé + non
		/// expiré, pose activeCakeItemId et notifie le joueur (chat système).
		void HandleCakeActivation(ConnectedClient& client, uint32_t cakeItemId);

		/// Anniversaires SP3 — entretien (1 Hz) des buffs de gâteau : aura à
		/// TTL court re-rafraîchie sur le porteur + membres du GROUPE à
		/// portée tant que le gâteau est slotté et possédé (guilde = dette,
		/// le shard n'a pas l'appartenance de guilde) ; ET purge de
		/// minuit UTC (gâteau « mangé » : retiré de l'inventaire et des slots,
		/// notice + resync inventaire/barre). \param nowMonotonicMs horloge
		/// monotone des auras (l'expiration jour J utilise l'horloge UTC).
		void TickCakeBuffs(uint64_t nowMonotonicMs);

		/// Combat SP3 — applique tous les effets d'un sort validé (débit ressource,
		/// cooldown, dégâts/soins/auras/menace) et émet les messages associés.
		void ResolveSpellCast(ConnectedClient& client, const SpellDef& spell, EntityId targetEntityId);

		/// SP-C — résout un cast validé par compétence de classe (chemin additif, jamais
		/// appelé si le fallback kit profil SP3 s'applique). Effets :
		///   Damage/SingleEnemy → DirectDamage × powerValue via ResolveAttackRoll/ApplyPlayerDamageToMob.
		///   Damage/AreaAroundSelf → même chose sur tous les mobs dans areaRadiusMeters.
		///   Heal/SingleAlly → soin direct × powerValue × damagePerHit (chemin DirectHeal SP3).
		///   Defense → aura DamageReductionPercent 8 s sur le casteur (percent clampé [5,50]).
		/// Débite la ressource, arme le cooldown, émet SendResourceUpdate et les CombatEvents.
		/// \param client         Casteur autoritaire (non mort, ressource vérifiée avant appel).
		/// \param cs             Définition immuable du skill (ptr non nul garanti par l'appelant).
		/// \param targetEntityId Entité résolue par HandleCastRequest (0 = AoE/soi).
		void ResolveClassSkillCast(ConnectedClient& client, const ClassSkillDef& cs, EntityId targetEntityId);

		/// Combat SP2/SP3 — applique des dégâts (déjà jetés/multipliés) d'un joueur
		/// sur un mob : PV, événement dynamique, mort/loot/XP, CombatEvent broadcast.
		/// Factorisé entre l'auto-attaque (HandleAttackRequest) et les sorts.
		void ApplyPlayerDamageToMob(ConnectedClient& attacker, MobEntity& target, uint32_t rolledDamage, uint32_t eventFlags);

		/// Combat SP3 — broadcast la liste complète des auras d'une entité aux
		/// clients intéressés (idempotent côté client).
		void BroadcastAuraUpdate(EntityId entityId, const std::vector<ActiveAura>& auras);

		/// Combat SP4 — pousse les tables de menace modifiées (≤ 1/s par mob).
		/// Appelée depuis Simulate.
		void PushThreatUpdates();

		/// Combat SP4 — broadcast immédiat de la table de menace d'un mob (liste
		/// vide = effacement côté client : mort, evade, reset).
		void BroadcastThreatUpdate(MobEntity& mob);

		/// Apply one mob attack against its current target when in range.
		bool TryMobAttackPlayer(MobEntity& mob, ConnectedClient& target);

		/// Add one item stack to the player's authoritative inventory.
		void AddItemToInventory(ConnectedClient& client, const ItemStack& item);

		/// Apply one authoritative quest event and emit any resulting deltas.
		void ApplyQuestEvent(ConnectedClient& client, QuestStepType eventType, std::string_view targetId, uint32_t amount, std::string_view reason);

		/// EXT-3 — post-traitement des deltas de quête d'un client après ApplyEvent :
		/// verse la récompense des quêtes auto-complétées (stamp completedAtEpochMs +
		/// GrantQuestReward), envoie chaque QuestDelta au client, puis persiste l'état.
		/// Partagé par l'acteur et les coéquipiers crédités (fan-out partyShared),
		/// pour éviter toute divergence de traitement entre les deux chemins.
		void FinalizeQuestDeltas(ConnectedClient& client, std::vector<QuestProgressDelta>& deltas, std::string_view reason);

		/// Send the current quest journal state after the client handshake succeeds.
		void SendQuestStateBootstrap(const ConnectedClient& receiver);

		/// SP1 quêtes — le joueur accepte une quête au PNJ giver (Offered -> Active).
		void HandleAcceptQuest(const Endpoint& endpoint, const QuestAcceptRequestMessage& msg);

		/// SP1 quêtes — le joueur rend une quête (ReadyToTurnIn -> Completed) : récompenses versées ici.
		void HandleTurnInQuest(const Endpoint& endpoint, const QuestTurnInRequestMessage& msg);

		// --- Lot 3 du 08/12/2026 — moteur de quêtes (ServerAppQuests.cpp, ServerAppQuestWorld.cpp,
		//     docs/world/QUETES.md) ---

		/// Le joueur abandonne une quête en cours : elle redevient proposée, progression perdue.
		void HandleAbandonQuest(const Endpoint& endpoint, const QuestAbandonRequestMessage& msg);

		/// Ce que les conditions d'accès d'une quête regardent chez \p client (faction, classe,
		/// niveau). Les vues pointent dans \p client : ne pas garder au-delà de l'appel.
		QuestPlayerProfile QuestProfileOf(const ConnectedClient& client) const;
		/// Conditions d'accès, puis tour de la quête chez son PNJ (QST-20).
		QuestEligibility QuestEligibilityOf(const ConnectedClient& client, const QuestDefinition& def) const;

		/// Aide après réussite : quand \p actor termine la quête \p def, chaque membre de son
		/// groupe à portée de partage qui l'a déjà terminée touche 25 % de son expérience, une
		/// fois par jour UTC et par quête (clé `server.quest.help_reward_percent`).
		void GrantQuestHelpRewards(ConnectedClient& actor, const QuestDefinition& def);

		/// Crédite un événement de quête au SEUL \p client (pas de partage de groupe : chaque
		/// joueur est contrôlé pour lui-même par le tick). \param save persister après un
		/// simple progrès ; un changement de statut est toujours persisté.
		void ApplyQuestEventSolo(ConnectedClient& client, QuestStepType eventType, std::string_view targetId,
			uint32_t amount, std::string_view reason, bool save);

		/// Charge world/<monde>/quest_spots.json (points et objets de quête). Signale les étapes
		/// de quête qui visent un point ou un objet inconnu. \return faux si un fichier est invalide.
		bool InitQuestSpots();

		/// Le joueur examine ou actionne l'objet de quête \p objectId (TalkRequest
		/// « object:<id> ») : portée et vie vérifiées, puis événement Interact `object:<id>`.
		void HandleQuestObjectUse(ConnectedClient& client, std::string_view objectId);

		/// Le joueur parle au PNJ \p npcTargetId : remet les objets que ses quêtes en cours lui
		/// destinent (étapes Deliver), dans la limite de ce qu'il porte. Les objets quittent le sac.
		void DeliverQuestItems(ConnectedClient& client, std::string_view npcTargetId);

		/// Tick des quêtes (1 Hz) : délais dépassés, mort, points atteints, secondes de survie,
		/// défenses. \param nowMs horloge monotone (ms).
		void TickQuests(uint64_t nowMs);

		/// Fait avancer les défenses en cours et en ouvre une quand un participant entre dans
		/// un point à défendre.
		void TickQuestDefenses(uint64_t nowMs);

		/// Abandonne les défenses de l'exemplaire \p instanceId (exemplaire détruit).
		void DestroyInstanceQuestDefenses(uint32_t instanceId);

		// --- Lot 3 bis (09/12/2026) : escortes et infiltrations (ServerAppQuestRoutes.cpp).

		/// Charge world/<monde>/quest_routes.json (escortes, gardes). Signale les étapes de
		/// quête qui visent une escorte ou une zone gardée inconnue. \return faux si un fichier
		/// est invalide.
		bool InitQuestRoutes();

		/// Tick des escortes et des gardes (5 Hz). \param nowMs horloge monotone (ms).
		void TickQuestRoutes(uint64_t nowMs);
		/// METEO.1 (ServerAppWeather.cpp) — charge les climats et les réglages game.weather.*.
		/// Fichier absent ou invalide : temps clair partout (journalisé), le shard démarre.
		void InitWeather();
		/// METEO.1 — envoie à chaque joueur la météo de sa région quand elle change (0,5 Hz par
		/// joueur, étalé). Lune, Enfers et cartes d'intérieur : temps clair.
		void TickWeather();
		/// METEO.1 — saison en cours (réglage, /setseason ou cycle).
		engine::world::weather::Season CurrentSeason(uint64_t unixMs) const;
		/// METEO.1 — région (identifiant de places.json) sous un point ; vide hors de toute région.
		std::string WeatherRegionAt(float x, float z);
		/// METEO.1 — météo d'une région, /setweather compris.
		engine::world::weather::WeatherSample WeatherOfRegion(const std::string& regionId, uint64_t unixMs) const;

		// --- Lot 4 (10/12/2026) — opérations multifactions (ServerAppOperations.cpp) ---

		struct OperationLive;
		/// Charge operations/operations.json et résout ses points de quête (après
		/// InitQuestSpots). Une opération dont un point manque est écartée et signalée.
		/// \return faux si le fichier est présent mais invalide.
		bool InitOperations();
		/// Tick des opérations (2 Hz) : inscription des joueurs de l'aire, suivi du porteur
		/// de l'objet unique, temps, issues des missions, suivi affiché.
		void TickOperations(uint64_t nowMs);
		/// Applique au monde les événements d'une opération : objet posé ou retiré, messages,
		/// étape de quête créditée (mission réussie) ou quête échouée (mission manquée).
		void ApplyOperationEvents(OperationLive& live, const std::vector<OperationEvent>& events, uint64_t nowMs);
		/// Envoie à \p client le suivi de l'opération (message InstanceProgress réemployé
		/// hors exemplaire) : sa mission, où est l'objet, le temps restant.
		void SendOperationTracker(ConnectedClient& client, const OperationLive& live, uint64_t nowMs);
		/// Cible de dialogue kOperationTalkPrefix : \p operationId non vide = prendre l'objet
		/// de cette opération (touche E près de lui) ; vide = lâcher l'objet porté (/poser).
		void HandleOperationObjectUse(ConnectedClient& client, std::string_view operationId);

		/// Ouvre une escorte quand un participant est près de son départ, fait avancer celles
		/// en cours (ordres de marche, embuscades, crédit, échec).
		void TickQuestEscorts(uint64_t nowMs);

		/// Fait apparaître les gardes d'une zone quand un joueur s'y infiltre, les retire quand
		/// plus personne ne s'y infiltre, mène rondes, détection (cône de vision) et alerte.
		/// \param dtMs temps écoulé depuis le tick précédent (ms).
		void TickQuestGuards(uint64_t nowMs, uint32_t dtMs);

		/// IA d'un PNJ escorté, d'un chariot ou d'un garde en ronde : un pas vers sa cible.
		/// Appelé par UpdateMobAi à la place de l'IA ordinaire.
		void StepQuestScriptedMob(MobEntity& mob);

		/// IA d'une créature d'embuscade sans joueur à combattre : elle rejoint et frappe sa
		/// proie (le PNJ escorté). \return faux si la proie n'existe plus (IA ordinaire).
		bool UpdateQuestPredator(MobEntity& mob);

		/// Envoie au client sa jauge d'alerte si elle a changé depuis le dernier envoi.
		void SendStealthAlert(ConnectedClient& client, uint8_t level, StealthAlertState state, uint8_t seconds);

		/// EXT-2 quêtes — verse la récompense d'une quête terminée à \p client :
		/// XP (avec montées de niveau), or (wallet) et objets (inventaire), puis
		/// réplique les deltas inventaire/wallet. Partagé par le turn-in explicite
		/// (HandleTurnInQuest) et l'auto-complétion (ApplyQuestEvent). Ne modifie
		/// pas le statut de quête ni n'envoie de QuestDelta (à la charge du caller).
		void GrantQuestReward(ConnectedClient& client, const QuestDefinition& def);

		/// SP1 quêtes — envoie la liste des quêtes offertes/rendables d'un PNJ au client.
		void SendQuestGiverList(const ConnectedClient& receiver, std::string_view npcTargetId);
		/// FIX.22 — propose les quêtes que leurs prérequis rendent disponibles (Locked → Offered)
		/// et envoie leurs deltas au client. Appelé après un Talk et après un rendu de quête,
		/// pour que la suite d'une chaîne apparaisse sans fermer le dialogue.
		void RefreshQuestOffers(ConnectedClient& client);

		/// SP1 quêtes — sentinelle « non trouvé » pour FindClientQuestStateIndex.
		static constexpr size_t kInvalidQuestIndex = static_cast<size_t>(-1);

		/// SP1 quêtes — retrouve l'index de l'état de quête \p questId dans
		/// \p client.questStates. Renvoie kInvalidQuestIndex si absent.
		static size_t FindClientQuestStateIndex(const ConnectedClient& client, std::string_view questId);

		/// SP1 quêtes — contrôle de portée joueur/PNJ pour accept/turn-in.
		/// V1 : renvoie toujours true — la portée est aujourd'hui garantie côté
		/// client (le Talk n'est émis qu'à proximité du PNJ) ; le Talk serveur
		/// actuel route uniquement par targetId, sans vérifier de distance.
		/// TODO SP-ultérieur : durcir côté serveur (distance réelle joueur/PNJ).
		bool IsClientNearNpc(const ConnectedClient& client, std::string_view npcTargetId) const;

		/// Send the current event state snapshot for the receiver's zone.
		void SendDynamicEventBootstrap(const ConnectedClient& receiver);

		/// Send one inventory delta after a successful pickup.
		bool SendInventoryDelta(const ConnectedClient& receiver, std::span<const ItemStack> items);

		/// M35.1 — replicate wallet balances to the owning client (CurrencyChanged UI).
		bool SendWalletUpdate(const ConnectedClient& receiver);

		/// M35.2 — open vendor shop for one connected client.
		bool SendShopOpen(const ConnectedClient& receiver, uint32_t vendorId);

		/// M35.2 — authoritative buy from vendor stock.
		void HandleShopBuyRequest(const Endpoint& endpoint, const ShopBuyRequestMessage& message);

		/// M35.2 — authoritative sell-back at 25% buy price.
		void HandleShopSellRequest(const Endpoint& endpoint, const ShopSellRequestMessage& message);

		/// M35.4 — auction browse snapshot to one client.
		bool SendAuctionBrowseResult(const ConnectedClient& receiver, const AuctionBrowseRequestMessage& query);

		void HandleAuctionBrowseRequest(const Endpoint& endpoint, const AuctionBrowseRequestMessage& message);
		void HandleAuctionListItemRequest(const Endpoint& endpoint, const AuctionListItemRequestMessage& message);
		void HandleAuctionBidRequest(const Endpoint& endpoint, const AuctionBidRequestMessage& message);
		void HandleAuctionBuyoutRequest(const Endpoint& endpoint, const AuctionBuyoutRequestMessage& message);

		/// Advance expired auctions and apply mailed / live wallet + inventory updates.
		void ProcessAuctionHouseTick();

		void ApplyAuctionSettlement(const AuctionSettlement& settlement);

		// --- ETAPE2.8 — hôtel des ventes en base, une transaction par opération ---

		/// Opération sur l'annonce, faite en premier dans la transaction.
		enum class AuctionListingOp : uint8_t
		{
			Insert,    ///< mise en vente (identifiant attribué par la base)
			UpdateBid, ///< nouvelle enchère (annonce absente = AlreadyApplied)
			Delete,    ///< règlement : achat immédiat ou fin (annonce absente = déjà réglée)
		};

		/// Courrier d'un joueur absent (or et/ou objet), dans la même transaction.
		struct AuctionMailRow
		{
			uint64_t characterId = 0;
			uint32_t gold = 0;
			ItemStack item{};
		};

		/// Tout ce qu'une opération écrit, ensemble.
		struct AuctionTxPlan
		{
			AuctionListingOp op = AuctionListingOp::Insert;
			AuctionListingRecord listing{};
			uint32_t durationSeconds = 0; ///< Insert : durée de l'annonce
			std::vector<const ConnectedClient*> characters; ///< joueurs en ligne écrits en entier
			std::vector<AuctionMailRow> mail;
		};

		/// Plan + mémoire des joueurs touchés (bourse, sac, gâteaux) pour annuler en
		/// mémoire si la transaction échoue, et gains de chacun (pour basculer au
		/// courrier un joueur que ce shard ne possède plus).
		struct AuctionTxBuilder
		{
			struct Saved
			{
				ConnectedClient* client = nullptr;
				uint32_t gold = 0;
				std::vector<ItemStack> inventory;
				std::map<uint32_t, uint64_t> cakes;
				bool isPayer = false;      ///< débité ou objet retiré : doit être écrit
				uint32_t creditGold = 0;   ///< or ajouté en mémoire
				std::vector<ItemStack> creditItems; ///< objets ajoutés en mémoire
				bool mailed = false;       ///< basculé au courrier (plus écrit en entier)
			};
			AuctionTxPlan plan{};
			std::vector<Saved> saved;
			bool commitUncertain = false; ///< réponse d'un COMMIT perdue pendant les essais
			Saved* Find(ConnectedClient& client);
			/// Mémorise l'état du joueur (une fois) ; il sera écrit en entier.
			Saved& Remember(ConnectedClient& client, bool isPayer);
			/// Joueurs à écrire (hors basculés au courrier).
			std::vector<ConnectedClient*> Characters() const;
			/// Remet le joueur en l'état et envoie ses gains au courrier ; false si
			/// c'est un payeur (l'opération doit alors échouer) ou s'il est inconnu.
			bool ReplanAsMail(uint64_t characterKey);
			/// Remet bourse, sac et gâteaux des joueurs mémorisés.
			void Revert();
		};

		/// Vrai si l'hôtel des ventes vit en base (shard Linux avec base).
		bool AuctionInDb() const;
		/// Charge les annonces du shard depuis la base (et importe une fois l'ancien fichier).
		void LoadAuctionListingsFromDb();
		/// Exécute un plan en UNE transaction, identifiée par un identifiant d'opération
		/// (3 essais avec le même identifiant ; déjà présent = déjà appliquée). Les
		/// sauvegardes en file des joueurs concernés passent avant. Un joueur crédité
		/// que ce shard ne possède plus est crédité par courrier. Issue inconnue après
		/// une réponse de COMMIT perdue : Saved (la mémoire est gardée, jamais rendue
		/// deux fois). \param outListingId id attribué (Insert).
		CharacterDbSaveResult ExecuteAuctionTx(AuctionTxBuilder& tx, uint32_t* outListingId);
		CharacterDbSaveResult ExecuteAuctionTxOnce(const AuctionTxPlan& plan,
			const std::vector<PersistedCharacterState>& states, const std::vector<std::pair<float, uint64_t>>& extras,
			const std::string& operationId, uint32_t* outListingId, bool& outConnected, bool& outCommitUncertain,
			uint64_t& outRefusedCharacterKey);
		/// Import unique de l'ancien fichier d'annonces (une transaction + marqueur).
		void ImportAuctionListingsFile();
		/// Crédite un joueur : en mémoire s'il est en ligne sur ce shard (bourse pleine
		/// = courrier), sinon ligne de courrier dans la transaction.
		void PlanAuctionCredit(AuctionTxBuilder& tx, uint64_t characterKey, uint32_t gold, const ItemStack* item);
		/// Envoie bourse et sac à jour aux joueurs en ligne touchés.
		void NotifyAuctionParticipants(const AuctionTxBuilder& tx);
		/// Règle une annonce (achat immédiat ou fin) en une transaction : objet à
		/// l'acheteur (ou retour au vendeur), or au vendeur, remboursement éventuel,
		/// suppression de l'annonce. \param payer acheteur débité de \p payerCharge (achat immédiat).
		/// \return Saved, AlreadyApplied (annonce déjà réglée en base) ou un échec ;
		/// hors Saved, la mémoire est remise en l'état.
		CharacterDbSaveResult SettleAuctionInDb(const AuctionSettlement& settlement, uint32_t refundGold,
			uint64_t refundCharacterKey, ConnectedClient* payer, uint64_t payerCharge);
		void HandleAuctionListItemDb(ConnectedClient& client, const AuctionListItemRequestMessage& message);
		void HandleAuctionBidDb(ConnectedClient& client, AuctionListingRecord& row, uint32_t bidAmount);
		void HandleAuctionBuyoutDb(ConnectedClient& client, const AuctionListingRecord& row);
		/// Règle les annonces échues ; une annonce dont la transaction échoue est retentée dans une minute.
		void ProcessAuctionHouseTickDb();

		/// Refund gold to an online player or queue to persisted mailbox when offline.
		// Phase 3.7.5 — characterKey élargi à uint64 (alignement avec persistenceCharacterKey).
		void RefundGoldToCharacter(uint64_t characterKey, uint32_t amountGold, std::string_view reason);

		/// Dépose de l'or et/ou une pile d'objets dans le courrier d'un personnage hors
		/// ligne. ETAPE2.1 : avec une base, ajoute une ligne `character_mailbox` (fusionnée
		/// à la connexion) ; sans base, met à jour le fichier .ini du personnage.
		bool DepositMailboxDelivery(uint64_t characterKey, uint32_t goldDelta, const ItemStack* itemOptional);

		ConnectedClient* FindConnectedClientByCharacterKey(uint64_t characterKey);

		/// Remove \p quantity of \p itemId from bags (merge stacks); fails if insufficient.
		bool RemoveStackFromInventory(ConnectedClient& client, uint32_t itemId, uint32_t quantity, std::string& outError);

		/// Send one quest delta after a successful quest state update.
		bool SendQuestDelta(const ConnectedClient& receiver, const QuestProgressDelta& delta);

		/// Send one dynamic event state update to one client.
		bool SendDynamicEventState(
			const ConnectedClient& receiver,
			const DynamicEventState& eventState,
			std::string_view notificationText,
			uint32_t rewardExperience,
			uint32_t rewardGold,
			std::span<const ItemStack> rewardItems);

		/// Broadcast one dynamic event state update to clients in the same zone.
		void BroadcastDynamicEventState(
			const DynamicEventState& eventState,
			std::string_view notificationText,
			uint32_t rewardedClientId,
			uint32_t rewardExperience,
			uint32_t rewardGold,
			std::span<const ItemStack> rewardItems);

		/// Refresh spawn/despawn replication for every connected client.
		void RefreshReplication();

		/// Refresh spawn/despawn replication for one connected client.
		void RefreshReplicationForClient(ConnectedClient& client);

		/// Build the list of relevant replicated entities for one client.
		void BuildRelevantEntityIds(const ConnectedClient& client, std::vector<EntityId>& outEntityIds) const;

		/// Convert one connected client to the minimal replicated entity state.
		EntityState BuildEntityState(const ConnectedClient& client) const;

		/// Convert one replicated mob to the minimal replicated entity state.
		EntityState BuildEntityState(const MobEntity& mob) const;

		/// Convert one replicated loot bag to the minimal replicated entity state.
		EntityState BuildEntityState(const LootBagEntity& lootBag) const;

		/// Fill a snapshot payload for a replicated player or mob entity.
		bool TryBuildSnapshotEntity(EntityId entityId, SnapshotEntity& outEntity) const;

		/// Return true when the client should receive the combat event broadcast.
		bool ShouldBroadcastCombatEventToClient(const ConnectedClient& receiver, EntityId attackerEntityId, EntityId targetEntityId) const;

		/// Broadcast one authoritative combat event to interested clients.
		void BroadcastCombatEvent(const CombatEventMessage& message);

		// ETAPE3.2 — SendSpawn / SendDespawn retirés : le snapshot en delta porte les
		// apparitions et les retraits.

		/// Send a combat event packet to one interested client.
		bool SendCombatEvent(const ConnectedClient& receiver, const CombatEventMessage& message);

		/// Send one chat relay line to one client (M29.1).
		bool SendChatRelay(const ConnectedClient& receiver, const ChatRelayMessage& message);

		/// Send one emote relay event to one client (M29.3).
		bool SendEmoteRelay(const ConnectedClient& receiver, const EmoteRelayMessage& message);

		/// Send a zone change packet after a validated authoritative transition.
		bool SendZoneChange(const ConnectedClient& receiver, const ZoneChangeMessage& message);

		/// Send a welcome packet to the given connected client.
		bool SendWelcome(const ConnectedClient& client);

		/// R1-B — pousse les stats dérivées complètes (PLAYER_STATS) au client à
		/// l'enter-world. Recalcule depuis le moteur (faction/classe/sexe/niveau).
		/// Retourne false si tables absentes, char legacy (faction/classe vides) ou
		/// calcul/envoi échoué — non fatal pour le handshake (log seulement).
		bool SendPlayerStats(const ConnectedClient& client);
		/// PR-C — pousse la progression de niveau (niveau + XP courante + XP pour le
		/// niveau suivant) au client local pour la barre d'XP. Enter-world + gain d'XP.
		bool SendPlayerXpUpdate(const ConnectedClient& client);

		/// Send one empty snapshot packet to the given connected client.
		/// ETAPE3.2 — construit et envoie le prochain snapshot (delta sur la base acquittée).
		bool SendSnapshot(ConnectedClient& client);

		/// Find a connected client by endpoint.
		ConnectedClient* FindClient(const Endpoint& endpoint);

		/// Find a connected client by endpoint.
		const ConnectedClient* FindClient(const Endpoint& endpoint) const;

		/// Find a connected client by replicated entity id.
		ConnectedClient* FindClientByEntityId(EntityId entityId);

		/// Find a connected client by replicated entity id.
		const ConnectedClient* FindClientByEntityId(EntityId entityId) const;

		/// TG.2 — reconstruit les 3 index O(1) sur m_clients depuis zéro. Appelé après une
		/// suppression dans m_clients (erase) qui décale les indices ; pas nécessaire après
		/// un push_back/emplace_back (les indices existants restent valides, on insère juste
		/// la nouvelle entrée). Coût O(N) où N = m_clients.size().
		void RebuildClientIndexes();

		/// Find a mob by replicated entity id.
		MobEntity* FindMobByEntityId(EntityId entityId);

		/// Find a mob by replicated entity id.
		const MobEntity* FindMobByEntityId(EntityId entityId) const;

		/// Find a loot bag by replicated entity id.
		LootBagEntity* FindLootBagByEntityId(EntityId entityId);

		/// Find a loot bag by replicated entity id.
		const LootBagEntity* FindLootBagByEntityId(EntityId entityId) const;

		/// Return the cell grid attached to the requested zone, creating it on first use.
		/// Monde « Royaumes » : toutes les cellules partagent UNE grille (celle de la carte,
		/// \ref engine::world::cells::kCellWorldMapId), couvrant tout le continent.
		CellGrid* GetOrCreateZoneGrid(uint32_t zoneId);

		/// Monde « Royaumes » — lit `world.active_zone` ; en monde en cellules, charge
		/// `world/royaumes/start_locations.json` (départs par faction, repli par race, + cellules générées)
		/// et la marge d'activation des régions. \return false si le monde en cellules
		/// est demandé mais que ses données générées sont absentes (boot refusé).
		bool InitCellWorld();

		/// Monde « Royaumes » — recalcule les régions actives à partir des joueurs
		/// (une fois par seconde, avant UpdateSpawners). No-op hors monde en cellules.
		void RefreshRegionActivity();

		/// ETAPE4.5 — applique ou lève le délestage : plafond d'entités par client réduit,
		/// IA de repos et d'ambiance ralenties de moitié, plus de nouveau PNJ d'ambiance.
		/// \p active = état du délestage. Thread de tick.
		void ApplyLoadShedding(bool active);

		/// ETAPE4.3 — recalcule m_evaluatedSpawners : spawners hors cellules, ceux des
		/// régions chaudes (RegionLifecycle::IsWarm), et ceux des régions déjà parcourues
		/// qui ont encore un mob vivant (jamais de mob abandonné dans une région froide).
		void RebuildEvaluatedSpawners();

		/// ETAPE4.3 — clé compacte d'une région (cellule de 10 km d'une carte) pour
		/// m_spawnersByRegion : son identifiant de zone (unique toutes cartes).
		static uint32_t RegionKey(const engine::world::cells::MapCell& region);

		/// Monde « Royaumes » — met à jour la région (zoneId = cellule) du joueur d'après
		/// sa position : présence, événement de quête « zone:<id> ». Aucun message réseau
		/// (le monde est continu). No-op hors monde en cellules.
		void UpdateClientRegion(ConnectedClient& client);

		/// Monde « Royaumes » — vrai si le point global (x, z) de la carte \p map est dans
		/// une cellule générée de cette carte. Toujours vrai hors monde en cellules.
		bool IsInsideGeneratedWorld(float positionX, float positionZ,
			engine::world::cells::CellMap map = engine::world::cells::CellMap::Royaumes) const;

		/// Monde « Royaumes » — à l'entrée en monde : si la position chargée n'est pas
		/// dans une cellule générée, ou si elle provient d'une zone historique (repère
		/// local feyhin), le joueur est replacé au point de départ de sa race.
		/// Seconde carte : la carte vient de la zone persistée (cellule des Enfers ou des
		/// Royaumes) ; sans zone persistée (nouveau personnage), de la carte du départ
		/// de sa race (démons : les Enfers). Une relocalisation prend la carte du départ.
		/// \param persistedZoneFromFile zone lue dans le fichier personnage (nullopt si absent).
		/// Hors monde en cellules : un personnage sauvegardé dans une cellule (retour
		/// arrière) revient en zone 1 au point character_creation.default_spawn.*.
		/// \return true si la position a été changée (le client doit en être informé).
		bool NormalizeCellWorldLoginPosition(ConnectedClient& client, std::optional<uint32_t> persistedZoneFromFile);

		/// Initialize moderation audit log (M29.2).
		void InitModerationAuditSubsystem();

		/// Load banned character keys from content-relative ban list file.
		void LoadChatBanFile();

		/// Persist banned character keys to content-relative ban list file.
		void SaveChatBanFile();

		/// Send one system line to a single client (M29.2).
		void SendChatSystemNotice(ConnectedClient& receiver, std::string_view text);

		/// Broadcast a global moderation announcement (M29.2).
		void BroadcastModerationAnnouncement(std::string_view text);

		/// Handle one parsed slash command; returns true when handled (no normal chat relay).
		bool HandleChatSlashCommand(ConnectedClient& sender, const ParsedChatSlashCommand& command);

		/// Resolve `P<id>` style display token to a connected client, or nullptr.
		ConnectedClient* FindConnectedClientByChatDisplayName(std::string_view displayToken);

		/// Disconnect and persist one client (e.g. `/kick`).
		void DisconnectConnectedClient(uint32_t clientId, std::string_view persistenceReason);

		/// True when \p receiver has ignored \p senderDisplay (case-insensitive ASCII).
		bool IsChatSenderIgnoredBy(const ConnectedClient& receiver, std::string_view senderDisplay) const;

		/// Report line to audit file or main log fallback.
		void AuditLogChatReport(std::string_view reporterDisplay, std::string_view targetDisplay, std::string_view reason);

		/// Moderation action to audit file or main log fallback.
		void AuditLogModeration(std::string_view action, std::string_view actorDisplay, std::string_view targetDisplay, std::string_view detail);

		// ------------------------------------------------------------------
		// M32.1 — Friend system helpers
		// ------------------------------------------------------------------

		/// Set a player online in the friend presence system and send FriendListSync.
		/// Call on successful client handshake (HandleHello, new client only).
		void OnClientLogin(ConnectedClient& client);

		/// Set a player offline in the friend presence system and notify online friends.
		/// Call before removing the client from m_clients.
		void OnClientLogout(const ConnectedClient& client);

		// ------------------------------------------------------------------
		// M32.2 — Party system helpers
		// ------------------------------------------------------------------

		/// Handle /invite <name> slash command dispatched from HandleChatSlashCommand.
		bool HandleInviteCommand(ConnectedClient& sender, std::string_view argsRemainder);

		/// Handle /leave slash command dispatched from HandleChatSlashCommand.
		bool HandleLeaveCommand(ConnectedClient& sender);

		/// Handle /loot <mode> slash command dispatched from HandleChatSlashCommand (leader only).
		bool HandleLootCommand(ConnectedClient& sender, std::string_view argsRemainder);

		/// Handle /pkick <name> slash command dispatched from HandleChatSlashCommand (leader only).
		bool HandlePartyKickCommand(ConnectedClient& sender, std::string_view argsRemainder);

		/// Broadcast a full PartyUpdate packet to every member of \p party.
		void BroadcastPartyUpdate(const Party& party);

		/// Send a single PartyUpdate packet to one client.
		bool SendPartyUpdate(const ConnectedClient& receiver, const Party& party);

		/// Distribute \p baseXp evenly among party members in range of the kill position.
		/// Falls back to granting \p baseXp only to the attacker when not in a party.
		void DistributePartyXp(ConnectedClient& attacker,
		                       float killPosX,
		                       float killPosZ,
		                       uint32_t baseXp);

		/// Applique un gain d'XP à \p client en franchissant les seuils de niveau.
		/// Sans tables de stats chargées, accumule simplement l'XP (comportement legacy).
		/// À chaque level-up : recalcul des stats au nouveau niveau, soin complet,
		/// re-push de la feuille de stats au client et persistance du personnage.
		void ApplyLevelUpsAfterXp(ConnectedClient& client, uint32_t gainedXp);

		/// Apply the current party loot mode when spawning a loot bag for \p killerClient.
		/// Returns the entityId that should own the bag (0 = public/FFA).
		EntityId ResolvePartyLooterEntityId(const ConnectedClient& killerClient);

		/// Send FriendListSync packet to \p receiver containing \p records (amis acceptés +
		/// demandes reçues) décorés de la présence courante (thread de tick).
		/// FIX.4 : la liste est fournie par l'appelant (lue en base hors du tick).
		void SendFriendListSync(const ConnectedClient& receiver, const std::vector<FriendRecord>& records);

		/// Broadcast a FriendStatusUpdate to all online friends of \p subject.
		void BroadcastFriendStatusUpdate(const ConnectedClient& subject, PresenceStatus status);

		/// Handle /friend sub-command dispatched from HandleChatSlashCommand.
		bool HandleFriendCommand(ConnectedClient& sender, std::string_view argsRemainder);

		/// FIX.4 — exécute une action d'ami (\p sub : Add/Accept/Decline/Remove, \p targetName :
		/// nom du personnage visé) pour \p sender, qu'elle vienne de /friend ou d'un paquet
		/// dédié. Avec une base : opération SQL déposée dans la file de sauvegarde (hors tick),
		/// réponse et rafraîchissement des listes appliqués par ApplyFriendDbResults.
		/// Sans base : comportement historique (échec immédiat « no-DB mode »).
		/// \param notify envoie un message système au joueur (toujours vrai pour /friend).
		/// Thread de tick uniquement.
		void HandleFriendAction(ConnectedClient& sender, FriendSubCommand sub, const std::string& targetName, bool notify);

		/// FIX.4 — dépose la relecture de la liste d'amis de \p characterKey (connecté) ;
		/// \p announceOnline : prévenir ensuite ses amis connectés qu'il arrive (connexion).
		/// Sans base : envoie directement la liste vide (comportement historique).
		void RequestFriendListSync(uint64_t characterKey, bool announceOnline);

		/// FIX.4 — applique sur le thread de tick les résultats des opérations d'amis faites
		/// en base (listes, messages, présence). Appelé à chaque tick (ProcessMasterInbox).
		void ApplyFriendDbResults();

		/// FIX.4 — prévient les amis CONNECTÉS de \p subject (liste lue à sa connexion,
		/// ConnectedClient::friendCharacterKeys) de son changement de présence, sous son nom
		/// de personnage. Remplace, avec une base, l'ancien envoi à tous les joueurs.
		void NotifyFriendsOfPresence(const ConnectedClient& subject, PresenceStatus status);

		// ------------------------------------------------------------------
		// M35.3 — Direct player-to-player trade helpers
		// ------------------------------------------------------------------

		/// Handle /trade <name> slash command.
		bool HandleTradeCommand(ConnectedClient& sender, std::string_view argsRemainder);

		/// Handle an incoming TradeAccept packet from a client.
		void HandleTradeAccept(const Endpoint& endpoint, const TradeAcceptMessage& message);

		/// Handle an incoming TradeDecline packet from a client.
		void HandleTradeDecline(const Endpoint& endpoint, const TradeDeclineMessage& message);

		/// Handle an incoming TradeAddItem packet from a client.
		void HandleTradeAddItem(const Endpoint& endpoint, const TradeAddItemMessage& message);

		/// Handle an incoming TradeSetGold packet from a client.
		void HandleTradeSetGold(const Endpoint& endpoint, const TradeSetGoldMessage& message);

		/// Handle an incoming TradeLock packet from a client.
		void HandleTradeLock(const Endpoint& endpoint, const TradeLockMessage& message);

		/// Handle an incoming TradeConfirm packet from a client.
		void HandleTradeConfirm(const Endpoint& endpoint, const TradeConfirmMessage& message);

		/// Handle an incoming TradeCancel packet from a client.
		void HandleTradeCancelPacket(const Endpoint& endpoint, const TradeCancelMessage& message);

		/// Send a TradeWindowUpdate snapshot to both sides of the active session.
		void BroadcastTradeWindowUpdate(uint32_t clientIdA, uint32_t clientIdB);

		/// Send a TradeComplete notification to both sides.
		void BroadcastTradeComplete(uint32_t clientIdA, uint32_t clientIdB);

		/// Send a TradeCancelled notification to both sides and cancel the session.
		void BroadcastTradeCancelled(uint32_t clientIdA, uint32_t clientIdB, std::string_view reason);

		/// Write one trade audit log line (player_trade_log equivalent, runtime only).
		void LogTradeAudit(
			uint32_t clientIdA,
			uint32_t clientIdB,
			const std::string& itemsA,
			const std::string& itemsB,
			uint32_t goldA,
			uint32_t goldB);

		// ------------------------------------------------------------------
		// M36.1 — Gathering / harvesting resource nodes helpers
		// ------------------------------------------------------------------

		/// Initialize the GatheringSystem from content JSON files.
		bool InitGathering();

		/// Handle a HarvestRequest packet from a client.
		void HandleHarvestRequest(const Endpoint& endpoint, const HarvestRequestMessage& message);

		/// Handle a HarvestCancelRequest packet from a client.
		void HandleHarvestCancelRequest(const Endpoint& endpoint, const HarvestCancelRequestMessage& message);

		/// Advance gathering sessions each server tick.
		void TickGathering();

		/// Send a HarvestCancelled packet to one client.
		bool SendHarvestCancelled(const ConnectedClient& receiver, EntityId nodeEntityId, HarvestCancelReason reason);

		// ------------------------------------------------------------------
		// M36.2 — Crafting / profession skill system helpers
		// ------------------------------------------------------------------

		/// Initialize the CraftingSystem from content JSON.
		bool InitCrafting();

		/// Handle an incoming LearnProfessionRequest packet.
		void HandleLearnProfessionRequest(const Endpoint& endpoint, const LearnProfessionRequestMessage& message);

		/// Handle an incoming CraftRecipeListRequest packet.
		void HandleCraftRecipeListRequest(const Endpoint& endpoint, const CraftRecipeListRequestMessage& message);

		/// Handle an incoming CraftRequest packet.
		void HandleCraftRequest(const Endpoint& endpoint, const CraftRequestMessage& message);

		/// Handle an incoming CraftCancelRequest packet.
		void HandleCraftCancelRequest(const Endpoint& endpoint, const CraftCancelRequestMessage& message);

		/// Advance crafting sessions each server tick.
		void TickCrafting();

		/// Send a ProfessionUpdate snapshot to one client.
		bool SendProfessionUpdate(const ConnectedClient& receiver);

		/// Build ProfessionEntry list from PersistedCharacterState and push to ConnectedClient.
		void ApplyPersistedProfessions(ConnectedClient& client, const PersistedCharacterState& state);

		engine::core::Config m_config;
		CharacterPersistenceStore m_characterPersistence;
		/// R1-A — tables de stats du personnage (JSON embarqué), chargées une seule fois
		/// (lazy, au 1er HandleHello) via CharacterStatsTables::FromEmbedded. nullopt si le
		/// JSON est invalide → les PV par défaut sont conservés (pas de régression).
		std::optional<engine::server::gameplay::CharacterStatsTables> m_statsTables;
		/// R1-A — passe à true une fois la tentative de chargement de m_statsTables effectuée
		/// (évite de réessayer + de logguer l'avertissement à chaque Hello si elle échoue).
		bool m_statsTablesLoadAttempted = false;
		AuctionHouseService m_auctionHouse;
		/// M35.1 — currency definitions + validation caps (config/currencies.json).
		CurrencyConfig m_currencyConfig{};
		PlayerWalletService m_playerWallet{m_currencyConfig};
		/// M35.2 — vendor definitions (`config/vendors.json`) + finite stock book.
		VendorCatalog m_vendorCatalog{};
		VendorStockBook m_vendorStock{};
		/// Chantier 2 SP-A — catalogue d'objets (game/data/items/items.json).
		/// SOURCE AUTORITAIRE : slot + bonus d'un objet équipé sont lus ici, jamais
		/// fournis par le client. Chargé une fois à l'Init (m_itemCatalogLoaded).
		engine::items::ItemCatalog m_itemCatalog{};
		bool m_itemCatalogLoaded = false;
		EventRuntime m_eventRuntime;
		QuestRuntime m_questRuntime;
		SpawnerRuntime m_spawnerRuntime;
		/// Playtest 17/12/2026 — obstacles fixes du décor (spawners.json « obstacles ») :
		/// MoveMobTowards repousse les mobs hors de ces cercles (rempli à l'init des spawners).
		engine::server::movement::StaticObstacleMap m_staticObstacles;
		/// Combat SP1 — catalogue d'archétypes de créatures (stats data-driven,
		/// initialisé par InitSpawners avant le chargement des spawners).
		CreatureArchetypeLibrary m_archetypeLibrary;
		/// Monde vivant — paramètres de l'horloge monde (mêmes clés que le master :
		/// game.worldclock.*), lus à l'init pour les horaires des PNJ d'ambiance.
		engine::world::WorldClockParams m_worldClockParams{};
		/// Combat SP3 — kits de sorts par profil (gameplay/spells/*.json), strict.
		SpellKitLibrary m_spellKits;
		/// SP-B — bibliothèque des compétences par-classe (gameplay/class_skills/*.json), stricte.
		ClassSkillLibrary m_classSkills;
		/// Combat SP2 — RNG des jets d'attaque (précision/critique), seedé au
		/// constructeur. Main thread du tick monde uniquement (pas de verrou).
		std::mt19937 m_combatRng;
		ZoneTransitionMap m_zoneTransitionMap;
		TickScheduler m_tickScheduler;
		UdpTransport m_transport;
		std::vector<Datagram> m_pendingDatagrams;
		std::vector<ConnectedClient> m_clients;
		/// Présence unifiée (Niveau 1) : autorité UNIQUE de la présence shard-locale.
		/// Alimentée aux hooks login/logout/zone ; consommée par FriendSystem (par
		/// character_id) et, via GetPlayerPresenceSnapshot, par le heartbeat → master.
		/// Thread-safe en interne (découple thread gameplay / thread shard→master).
		ShardPresenceService m_shardPresence;
		/// TG.2 : index O(1) sur m_clients pour les 3 lookups chauds (Find/FindByEntityId/
		/// FindConnectedClient). Valeurs = index dans m_clients ; clé endpoint = (address<<16)|port.
		/// Maintenance : insertion incrémentale dans HandleHello, reconstruction complète dans
		/// DisconnectConnectedClient (rare). Wipe dans Init/Shutdown en même temps que m_clients.
		std::unordered_map<uint64_t, size_t> m_clientIndexByPackedEndpoint;
		std::unordered_map<uint32_t, size_t> m_clientIndexByClientId;
		std::unordered_map<EntityId, size_t> m_clientIndexByEntityId;
		std::vector<MobEntity> m_mobs;
		std::vector<LootBagEntity> m_lootBags;
		std::vector<LootTableEntry> m_lootTableEntries;

		/// Validation v12 (wire v13) — un point de réapparition typé d'une zone.
		struct RespawnPointDefinition
		{
			uint32_t zoneId = 0;
			uint8_t destinationType = 0; ///< kRespawnDestination* (0 cimetière, 1 auberge).
			float positionMetersX = 0.0f;
			float positionMetersY = 0.0f;
			float positionMetersZ = 0.0f;
			std::string ownerFactionId;       ///< Faction propriétaire du cimetière (vide/"-" = neutre partout). Ignoré pour les auberges.
			float       neutralRadiusM = 0.0f; ///< Rayon (m) dans lequel le cimetière est neutre (toutes factions). Défaut = globals.graveyard_default_faction_neutral_radius_m.
			std::string graveyardId;          ///< Lore v1.0.114 — jeton `gy=<id>` (vide : ancien fichier, ou auberge).
		};
		std::vector<RespawnPointDefinition> m_respawnPoints;
		std::vector<DynamicEventState> m_dynamicEvents;
		std::vector<SpawnerRuntimeState> m_spawners;
		/// Grilles d'intérêt par CARTE (zone historique, ou kCellWorldMapId pour le monde
		/// en cellules) — clé = engine::world::cells::MapIdOfZone(zoneId).
		std::unordered_map<uint32_t, CellGrid> m_zoneGrids;
		/// Monde « Royaumes » — vrai si `world.active_zone` = "royaumes".
		bool m_cellWorld = false;
		/// Monde « Royaumes » — départs par faction (repli par race) + cellules générées (start_locations.json).
		engine::world::StartLocationTable m_worldStarts;
		/// Monde « Royaumes » — régions (cellules) actives, recalculées chaque seconde.
		RegionActivity m_regionActivity;
		/// Seconde carte (Les Enfers) — portails entre cartes (world/<monde>/portals.json).
		PortalNetwork m_portalNetwork;
		/// Lore v1.0.141 — passages conditionnels d'une même carte (portes de l'Oracle).
		DoorPassages m_doorPassages;
		/// v1.0.146 — cartes instanciées : modèles et exemplaires vivants.
		InstanceDirectory m_instances;
		/// Boîte à outils (07/12/2026) — objets à deux états de toutes les cartes, et leurs
		/// états par portée (clé : identifiant d'exemplaire, 0 = monde persistant).
		Mechanisms m_mechanisms;
		/// Boîte à outils (10/12/2026) — murs invisibles de toutes les cartes
		/// (world/<carte>/blockers.json), vérifiés à chaque déplacement (HandleInput).
		WorldBlockers m_worldBlockers;
		std::unordered_map<uint32_t, MechanismStates> m_mechanismStates;
		/// Butin des gros coffres (08/12/2026) — tirages en cours (besoin / envie / passe).
		LootRolls m_lootRolls;
		/// Rencontres (boss à phases, groupes liés) et leurs déroulements par exemplaire.
		EncounterLibrary m_encounters;
		struct BossEncounterRun
		{
			uint32_t instanceId = 0;
			EntityId bossEntityId = 0;
			const EncounterDef* def = nullptr;  ///< appartient à m_encounters (stable après chargement)
			BossEncounterState state;
			std::vector<EntityId> phaseSummons;   ///< renforts de la phase en cours
			std::vector<EntityId> reinforcements; ///< vagues périodiques
			uint32_t summonWave = 0;              ///< nombre de vagues posées (angle de départ)
		};
		std::vector<BossEncounterRun> m_bossEncounters;
		struct LinkedGroupRun
		{
			struct Member { EntityId entityId = 0; float homeX = 0.0f, homeY = 0.0f, homeZ = 0.0f; };
			uint32_t instanceId = 0;
			const EncounterDef* def = nullptr;
			LinkedGroupState state;
			std::vector<Member> members;
		};
		std::vector<LinkedGroupRun> m_linkedGroups;
		/// Lot 3 (08/12/2026) — points et objets de quête (world/<monde>/quest_spots.json).
		QuestSpots m_questSpots;
		/// Lot 3 — une défense de quête en cours (un point, dans le monde ou un exemplaire).
		struct QuestDefenseRunState
		{
			size_t spotIndex = QuestSpots::kNone;    ///< indice dans m_questSpots
			uint32_t instanceId = 0;                 ///< 0 = monde persistant
			uint32_t zoneId = 0;                     ///< zone où apparaissent les vagues
			const QuestStepDefinition* step = nullptr; ///< étape « defend » (vagues) ; appartient à m_questRuntime
			QuestDefenseRun run;
			std::vector<EntityId> mobs;              ///< créatures des vagues encore suivies
			std::vector<uint32_t> participants;      ///< clientId de tous ceux qui y ont pris part
		};
		std::vector<QuestDefenseRunState> m_questDefenses;
		/// Lot 3 — prochain tick des quêtes (ms monotones).
		uint64_t m_nextQuestTickMs = 0;
		/// Lot 3 bis (09/12/2026) — escortes et gardes (world/<monde>/quest_routes.json).
		QuestRoutes m_questRoutes;
		/// Lot 3 bis — une escorte en cours (monde persistant).
		struct QuestEscortRunState
		{
			size_t routeIndex = QuestRoutes::kNone;  ///< indice dans m_questRoutes.Escorts()
			EntityId npc = 0;                        ///< PNJ escorté
			EntityId wagon = 0;                      ///< chariot (0 = aucun)
			QuestEscortRun run;
			std::vector<EntityId> attackers;         ///< créatures des embuscades encore suivies
			std::vector<uint32_t> participants;      ///< clientId de tous ceux qui y ont pris part
			/// Dernier seuil de vie du PNJ annoncé aux participants : 0 aucun, 1 la moitié,
			/// 2 le quart (la plaque d'un PNJ d'ambiance ne montre pas ses points de vie).
			uint8_t healthNotice = 0;
		};
		std::vector<QuestEscortRunState> m_questEscorts;
		/// Lot 3 bis — un garde d'infiltration (présent tant qu'un joueur s'infiltre dans sa zone).
		struct QuestGuardRunState
		{
			size_t guardIndex = QuestRoutes::kNone;  ///< indice dans m_questRoutes.Guards()
			EntityId entity = 0;                     ///< 0 = pas en jeu (zone vide ou garde abattu)
			size_t nextPoint = 0;                    ///< prochain point de la ronde
			bool forward = true;                     ///< sens de l'aller-retour
			uint64_t deadSinceMs = 0;                ///< instant de sa mort (0 = vivant ou jamais apparu)
			/// Jauge d'alerte de chaque joueur auprès de ce garde (clé : clientId).
			std::unordered_map<uint32_t, StealthGauge> gauges;
		};
		std::vector<QuestGuardRunState> m_questGuards;
		/// Lot 3 bis — état d'une zone gardée (une par zone et par carte).
		struct QuestGuardZoneState
		{
			std::string zone;
			engine::world::cells::CellMap map = engine::world::cells::CellMap::Royaumes;
			bool spawned = false;                    ///< ses gardes sont en jeu
			uint64_t emptySinceMs = 0;               ///< instant depuis lequel plus personne ne s'y infiltre
			ZoneAlert alert;
		};
		std::vector<QuestGuardZoneState> m_questGuardZones;
		/// Lot 3 bis — tick précédent des escortes et des gardes (ms monotones ; 0 = jamais).
		uint64_t m_lastQuestRouteTickMs = 0;
		/// Lot 4 (10/12/2026) — opérations multifactions (operations/operations.json).
		OperationCatalog m_operationCatalog;
		/// Lot 4 — une opération sur ce shard : sa tenue (phases, objet unique, missions) et
		/// ce qui la relie au monde.
		struct OperationLive
		{
			explicit OperationLive(OperationRun r) : run(std::move(r)) {}
			OperationRun run;                 ///< pointe sur une définition de m_operationCatalog
			engine::world::cells::CellMap map = engine::world::cells::CellMap::Royaumes;
			double areaX = 0.0, areaZ = 0.0;  ///< centre de l'aire (point de repos de l'objet)
			float areaRadiusM = 0.0f;
			EntityId objectEntity = 0;        ///< entité de l'objet posé (0 = porté ou absent)
			uint64_t endedAtMs = 0;           ///< fin de la dernière tenue (suivi encore affiché un instant)
			uint64_t lastTrackerMs = 0;
			bool trackerDirty = false;        ///< un changement est à montrer au prochain tick
			std::unordered_set<uint32_t> trackerClients; ///< clientId qui affichent le suivi
		};
		std::vector<OperationLive> m_operations;
		uint64_t m_lastOperationTickMs = 0;
		/// v1.0.146 — spawners des modèles (carte des Intérieurs), recopiés dans chaque exemplaire.
		struct InstanceTemplateSpawner
		{
			std::string templateId;
			SpawnerDefinition definition;
		};
		std::vector<InstanceTemplateSpawner> m_instanceSpawners;
		/// v1.0.146 — mob d'un exemplaire (sans spawner : ni réapparition ni région).
		struct InstanceMob
		{
			EntityId entityId = 0;
			uint32_t archetypeId = 0;
			bool reported = false;        ///< mort signalée à l'annuaire (« kill:<archétype> »)
			uint64_t deadSinceMs = 0;     ///< retiré du monde kInstanceCorpseMs après sa mort
		};
		std::unordered_map<uint32_t, std::vector<InstanceMob>> m_instanceMobs;
		/// v1.0.146 — exemplaire quitté par déconnexion (clé : personnage) : retour possible
		/// tant qu'il vit (I3 a). Effacé au retour, à la fin ou à la destruction de l'exemplaire.
		struct InstanceRejoin
		{
			uint32_t instanceId = 0;
			uint64_t groupKey = 0;
			std::string templateId;
			float x = 0.0f, y = 0.0f, z = 0.0f;
			engine::world::cells::CellMap returnMap = engine::world::cells::CellMap::Royaumes;
			float returnX = 0.0f, returnY = 0.0f, returnZ = 0.0f;
			uint32_t sourceShardId = 0; ///< v1.0.146 : shard d'origine (transfert)
		};
		std::unordered_map<uint64_t, InstanceRejoin> m_instanceRejoin;
		/// v1.0.146 (I6 b) — shard d'instances (`server.role` = "instances") : n'envoie
		/// jamais ses portes vers un autre shard.
		bool m_instancesRole = false;
		std::atomic<uint32_t> m_masterShardId{ 0 };
		/// v1.0.146 — arrivées par transfert attendues (clé : personnage), expirées après 60 s.
		struct PendingInstanceArrival
		{
			engine::network::InstanceTransferPayload payload;
			uint64_t expiresAtMs = 0;
		};
		std::unordered_map<uint64_t, PendingInstanceArrival> m_instanceArrivals;
		/// v1.0.146 — groupe dont des membres sont partis vers le shard d'instances (clé :
		/// clé d'exemplaire) : membres connus et partis, oublié 15 min après le dernier départ.
		struct TransferredParty
		{
			std::unordered_set<uint64_t> members;     ///< personnages du groupe au dernier départ
			std::unordered_set<uint64_t> transferred; ///< personnages partis vers l'exemplaire
			uint64_t touchedMs = 0;
		};
		std::unordered_map<uint64_t, TransferredParty> m_transferredParties;
		/// v1.0.146 — boîtes avec le master (sous m_masterInboxMutex).
		std::vector<engine::network::InstanceTransferPayload> m_pendingInstanceArrivals;
		std::vector<engine::network::InstanceTransferPayload> m_instanceTransferOutbox;
		/// Lot 3.4 — groupes du master : boîtes (sous m_masterInboxMutex), derniers états
		/// connus (clé : groupe) et groupe de chaque personnage, envoi des statistiques.
		std::vector<engine::network::GroupStatePayload> m_pendingGroupStates;
		std::vector<engine::network::GroupNoticePayload> m_pendingGroupNotices;
		std::vector<engine::network::GroupCommandPayload> m_groupCommandOutbox;
		std::vector<engine::network::GroupStatsPayload> m_groupStatsOutbox;
		std::unordered_map<uint32_t, engine::network::GroupStatePayload> m_masterGroups;
		std::unordered_map<uint64_t, uint32_t> m_masterGroupOfCharacter;
		uint64_t m_nextGroupStatsMs = 0;
		/// v1.0.123 — masques de lave des Enfers (InitLavaHazard).
		LavaHazard m_lavaHazard;
		/// v1.0.124 — lignes maritimes (world/<monde>/sea_lines.json : pontons, quais, trajets).
		SeaLines m_seaLines;
		/// v1.0.148 — défis de saut (world/<monde>/jump_challenges.json : plongeoir de Magistrya).
		JumpChallenges m_jumpChallenges;
		/// v1.0.125 — bateaux : horaire, entités répliquées, poses du tick courant.
		BoatFleet m_boatFleet;
		std::vector<EntityId> m_boatEntityIds;
		std::vector<BoatPose> m_boatPoses;
		double m_boatClockSec = 0.0; ///< horloge des bateaux (s, avance d'un tick à chaque tick)
		/// ETAPE4.3 (chantier 2.1) — cycle de vie des régions (Active / Loaded / Idle /
		/// Removal, délais world.region_idle_s et world.region_unload_s), mis à jour par
		/// RefreshRegionActivity (1 Hz).
		RegionLifecycle m_regionLifecycle;
		/// ETAPE4.3 — spawners du monde en cellules, par région (clé RegionKey), et
		/// spawners hors cellules (zones historiques, toujours évalués).
		std::unordered_map<uint32_t, std::vector<size_t>> m_spawnersByRegion;
		std::vector<size_t> m_spawnersOutsideCells;
		/// ETAPE4.3 — spawners parcourus par UpdateSpawners : hors cellules + régions
		/// chaudes + régions froides qui ont encore des mobs. Recalculé à 1 Hz.
		std::vector<size_t> m_evaluatedSpawners;
		/// ETAPE4.3 — régions dont les spawners sont dans m_evaluatedSpawners.
		std::unordered_set<uint32_t> m_evaluatedRegions;
		/// ETAPE4.3 — délai de grâce (ticks) avant le retrait des mobs d'un spawner inactif.
		uint32_t m_spawnerDespawnGraceTicks = 0;
		/// Retour d'un PNJ ou d'un animal paisible tué (server.npc.respawn_seconds, 30 s).
		uint32_t m_npcRespawnTicks = 0;
		/// ETAPE4.4 — vitesse par défaut des mobs (server.mob_move_speed_meters_per_second).
		float m_defaultMobMoveSpeed = 3.0f;
		/// ETAPE4.1 — réglages du sommeil et des classes de fréquence des mobs
		/// (server.mob_ai_hz, server.mob_ai.*), lus par InitSpawners.
		mob_activity::MobActivityConfig m_mobActivity{};
		/// ETAPE4.5 — réglages d'IA hors délestage (m_mobActivity est ralenti pendant).
		mob_activity::MobActivityConfig m_mobActivityNominal{};
		/// ETAPE4.5 (chantier 2.5) — délestage avec hystérésis, piloté par la durée du tick.
		LoadShedder m_loadShedder;
		/// ETAPE5.2 (chantier 1.5) — calage du tick (écart ≥ 3 s entre deux ticks) :
		/// l'éviction des clients UDP inactifs est suspendue 30 s (server.stall_guard.*).
		engine::core::StallGuard m_stallGuard;
		/// ETAPE5.4 — métriques de jeu (photo à 1 Hz) et mesures du tick qui l'alimentent.
		ShardMetricsBoard m_metricsBoard;
		/// FIX.6 — cadence du journal « Tick stats » (s, 0 = seulement sur changement ;
		/// -1 = pas encore lue dans la config) et dernier état journalisé.
		int64_t m_tickStatsLogIntervalSec = -1;
		size_t m_lastTickStatsClients = 0;
		bool m_lastTickStatsShedding = false;
		/// ETAPE5.6 — ordres du master (thread principal) et réponses (vers le master).
		std::mutex m_masterInboxMutex;
		std::vector<engine::network::MailDebitPayload> m_pendingMailDebits;
		std::vector<uint64_t> m_pendingMailboxPokes;
		std::vector<engine::network::MailDebitResultPayload> m_masterOutbox;
		/// ETAPE5.6 — courrier lu hors du tick pour un crédit en jeu (thread de la file).
		struct LiveMailboxRow
		{
			uint64_t id = 0;
			uint32_t gold = 0;
			uint32_t itemId = 0;
			uint32_t quantity = 0;
		};
		/// FIX.4 — résultat d'une opération d'amis faite en base (thread de la file),
		/// consommé par ApplyFriendDbResults sur le thread de tick.
		struct FriendDbResult
		{
			uint64_t characterKey = 0;            ///< joueur à l'origine de l'opération
			bool listLoaded = false;              ///< records/acceptedIds valides
			bool announceOnline = false;          ///< connexion : prévenir ses amis connectés
			std::vector<FriendRecord> records;    ///< amis acceptés + demandes reçues
			std::vector<uint64_t> acceptedIds;    ///< amis acceptés (présence)
			std::string notice;                   ///< message système à envoyer (vide = aucun)
			uint64_t otherKey = 0;                ///< autre personnage concerné (0 = aucun)
			std::string otherNotice;              ///< message système pour otherKey (s'il est connecté)
			std::vector<uint64_t> refreshKeys;    ///< personnages dont la liste est à relire
		};
		std::mutex m_friendDbMutex;
		std::vector<FriendDbResult> m_friendDbResults;
		/// FIX.4 — dépose \p work (exécuté avec une connexion du pool) dans la file de
		/// sauvegarde, à l'ordre des écritures de \p characterKey ; repli synchrone si la
		/// file refuse. Le résultat rempli est publié dans m_friendDbResults.
		void EnqueueFriendDbJob(uint64_t characterKey, std::function<void(MYSQL*, FriendDbResult&)> work);
		std::mutex m_liveMailboxMutex;
		std::vector<std::pair<uint64_t, std::vector<LiveMailboxRow>>> m_liveMailboxResults;
		/// ETAPE5.6 — prélèvement dont le COMMIT est incertain (réponse perdue, relecture
		/// impossible) : l'or reste retiré en mémoire et AUCUNE réponse n'est envoyée tant que
		/// la base n'a pas tranché (relecture à chaque tick sur une connexion neuve).
		struct UncertainMailDebit
		{
			engine::network::MailDebitPayload debit;
			uint32_t attempts = 0;
		};
		std::vector<UncertainMailDebit> m_uncertainMailDebits;
		/// Relit l'état des prélèvements incertains ; rend l'or si le COMMIT n'a pas eu lieu.
		void ResolveUncertainMailDebits();
		/// Traite les ordres du master (thread de tick).
		void ProcessMasterInbox();
		/// ADM.0 — commandes MJ en attente (thread principal → tick) et résultats.
		std::vector<engine::network::GmCommandRequestPayload> m_pendingGmCommands;
		std::vector<engine::network::GmCommandResultPayload> m_gmCommandResults;
		/// ADM.0 — au plus N commandes MJ exécutées par tick (le reste attend le suivant).
		static constexpr size_t kMaxGmCommandsPerTick = 16u;
		/// ADM.0 — exécute les commandes MJ en attente (thread de tick, depuis ProcessMasterInbox).
		void ProcessGmCommands();
		/// ADM.0 — exécute UNE commande MJ et remplit \p out (statut + lignes). Corps dans
		/// ServerAppGm.cpp (GmCommandExecutor, ami de ServerApp). Thread de tick.
		void ExecuteGmCommand(const engine::network::GmCommandRequestPayload& request,
			engine::network::GmCommandResultPayload& out);
		/// ADM.0 — l'exécuteur des commandes MJ (ServerAppGm.cpp) accède à l'état du tick.
		friend struct GmCommandExecutor;
		/// ADM.6 — mobs apparus par un maître de jeu (retirés à leur mort par
		/// PurgeDeadGmMobs, appelé à chaque tick par ProcessGmCommands).
		std::vector<EntityId> m_gmMobIds;
		/// ADM.6 — retire de la grille et du monde les mobs MJ morts.
		void PurgeDeadGmMobs();
		/// ADM.1 — annuaire des lieux (/tp <lieu>, /places), chargé au premier usage.
		gm::GmPlaceDirectory m_gmPlaces;
		bool m_gmPlacesLoaded = false;
		/// ADM.1 — charge m_gmPlaces au premier appel (ServerAppGmMovement.cpp). Sert aussi aux
		/// régions de la météo (METEO.1). Effet de bord : lecture disque au premier appel.
		const gm::GmPlaceDirectory& PlaceDirectory();
		/// METEO.1 — météo imposée par un maître de jeu à une région, jusqu'à untilUnixMs.
		struct WeatherOverride
		{
			engine::world::weather::WeatherKind kind = engine::world::weather::WeatherKind::Clear;
			float intensity = 0.0f;
			uint64_t untilUnixMs = 0;
		};
		engine::world::weather::WeatherSchedule m_weather;
		std::unordered_map<std::string, WeatherOverride> m_weatherOverrides;
		/// Saison fixe, ou cycle des saisons si m_weatherSeasonCycle.
		engine::world::weather::Season m_weatherSeason = engine::world::weather::Season::Neutral;
		bool m_weatherSeasonCycle = false;
		double m_weatherDaysPerSeason = 28.0; ///< jours de jeu par saison du cycle
		/// Lore v1.0.114 — cimetières des Royaumes et lieux secrets (InitDiscoveryCatalog).
		DiscoveryCatalog m_discoveryCatalog;
		/// ADM.1 — favoris de position des MJ (/mark, /gomark), par personnage. En
		/// mémoire : perdus au redémarrage du shard.
		std::unordered_map<uint64_t, std::map<std::string, gm::GmSavedPosition>> m_gmBookmarks;
		/// ADM.1 — envoie GmStateUpdate (drapeaux + multiplicateur) au client \p client.
		void SendGmState(const ConnectedClient& client);
		/// Prélève l'or d'un courrier dans la transaction qui passe le transfert à locked.
		/// \return le MailDebitResult à répondre, ou 0xFF si le COMMIT est incertain (pas de
		///         réponse : voir m_uncertainMailDebits).
		uint8_t ProcessMailDebit(const engine::network::MailDebitPayload& debit);
		/// Lit le courrier d'un personnage connecté (hors du tick) puis le crédite.
		void RequestLiveMailboxClaim(uint64_t characterKey);
		/// Crédite le courrier lu (thread de tick) ; les lignes sont supprimées par la
		/// sauvegarde suivante (mailboxClaimedIds), comme à la connexion.
		void ApplyLiveMailboxResults();
		/// ETAPE5.5 (chantier 3.5) — empreintes des blocs validés en base, par personnage
		/// (server.save.differential, server.save.full_every). Thread-safe.
		SavedBlockCache m_savedBlocks;
		bool m_differentialSaves = true;
		std::atomic<uint64_t> m_saveBlocksWritten{ 0 };
		std::atomic<uint64_t> m_saveBlocksSkipped{ 0 };
		std::atomic<uint64_t> m_savesWithoutWrite{ 0 }; ///< sauvegardes sans aucune écriture
		double m_lastTickSeconds = 0.0;
		double m_tickMaxSinceMetrics = 0.0;
		/// Construit et publie la photo des métriques (thread de tick, 1 Hz).
		/// \param mobsByClass POP.1 — mobs vivants par classe de population.
		void PublishGameplayMetrics(size_t asleepMobs, const engine::world::PopulationCounts& mobsByClass);
		/// ETAPE4.5 — plafond d'entités par client hors délestage, et facteur appliqué
		/// pendant (server.load_shedding.view_cap_factor, 0,5).
		uint32_t m_viewCapNominal = 0;
		double m_sheddingViewCapFactor = 0.5;
		/// ETAPE4.2 (chantier 2.6) — périodes (ticks) des travaux étalés par identifiant :
		/// évaluation de chaque spawner (server.spawners.evaluate_hz, 2 Hz), découverte de
		/// la carte par joueur (server.map_discovery_hz, 4 Hz), échéances des enchères (1 Hz).
		uint32_t m_spawnerEvalPeriodTicks = 1u;
		uint32_t m_mapDiscoveryPeriodTicks = 1u;
		uint32_t m_auctionExpiryPeriodTicks = 1u;
		/// Monde « Royaumes » — tick du prochain recalcul des régions actives (1 Hz).
		uint32_t m_nextRegionRefreshTick = 0;
		std::vector<EntityId> m_relevantEntityScratch;
		std::vector<SnapshotEntity> m_snapshotEntitiesScratch;
		EntityId m_nextServerEntityId = 0x200000000ull;
		uint16_t m_listenPort = 0;
		uint16_t m_tickHz = 0;
		/// Cache de ResolveMobAiIntervalTicks() (ticks entre deux pas d'IA de mob) et
		/// fréquence de tick pour laquelle il a été calculé (recalcul si elle change).
		mutable uint32_t m_mobAiIntervalTicksCache = 0;
		mutable uint16_t m_mobAiIntervalTicksCacheHz = 0;
		uint16_t m_snapshotHz = 0;
		uint32_t m_nextClientId = 1;
		uint32_t m_currentTick = 0;
		uint32_t m_characterAutosaveIntervalTicks = 0;
		uint32_t m_nextCharacterAutosaveTick = 0;
		uint32_t m_snapshotAccumulator = 0;
		/// TG.4 — cap top-N par distance des entités relayées par client (`BuildRelevantEntityIds`).
		/// 0 (défaut) = pas de cap (comportement historique). Lu au boot depuis la clé
		/// `server.replication.view_cap_entities` du config.json — opt-in pour éviter de couper
		/// silencieusement la visibilité sur les déploiements existants.
		uint32_t m_viewCapEntities = 0;
		bool m_initialized = false;
		bool m_stopRequested = false;

		// ------------------------------------------------------------------
		// TG.3 — split du thread receive (opt-in via `server.network.split_receive_thread`,
		// défaut false ⇒ comportement historique mono-thread préservé). Quand activé, un
		// thread dédié appelle `UdpTransport::Receive` en continu et empile les datagrammes
		// dans `m_networkIngressQueue` ; le thread tick (Run) draine la queue dans
		// `ProcessIncomingPackets`. Décorrèle la jitter réseau de la jitter gameplay.
		// ------------------------------------------------------------------
		bool m_splitReceiveThread = false;
		std::thread m_networkThread;
		std::mutex m_networkQueueMutex;
		/// Buffer rempli par le thread réseau et drainé (swap) par le thread tick à chaque
		/// `ProcessIncomingPackets`. Vide quand le mode n'est pas actif.
		std::vector<Datagram> m_networkIngressQueue;
		/// Signal d'arrêt vu par `NetworkPumpLoop` ; positionné dans `RequestStop`/`Shutdown`.
		std::atomic<bool> m_networkThreadStopRequested{false};

		/// TA.3 : gate de session UDP (optionnel, possédé par l'appelant). Voir
		/// SetAdmittedCharacterRegistry.
		AdmittedCharacterRegistry* m_admittedRegistry = nullptr;

		/// ETAPE3.1 — mode de chiffrement résolu dans Init (config
		/// `gameplay_udp.encryption`, défaut : required si un registre d'admission est
		/// branché, optional sinon).
		UdpEncryptionMode m_udpEncryptionMode = UdpEncryptionMode::Optional;
		/// ETAPE3.1 — sessions chiffrées par point de terminaison (clé = PackEndpointKey)
		/// et sels déjà utilisés. Thread-safe (mutex interne).
		UdpSessionTable m_udpSessions;
		/// ETAPE3.1 — datagrammes refusés (clair interdit, authentification ratée, rejeu).
		uint64_t m_udpRejectedDatagrams = 0;

		/// TA.3 — race condition Hello/Admit : le Hello UDP du client peut arriver au shard
		/// AVANT que le push d'admission TCP du master n'ait été traité (master émet le push
		/// puis répond au client ; UDP client→shard est souvent plus court que TCP master→shard
		/// par bufferisation). Sans buffer, le Hello est rejeté et le client ne réessaie pas.
		/// On garde donc en attente, pour un court TTL, les Hellos rejetés pour cause
		/// « not admitted » ; à chaque tick on les retraite si l'admission est devenue valide.
		/// Réécrit uniquement depuis le thread gameplay (HandleHello + DrainPendingHellos),
		/// pas besoin de mutex (le registry sous-jacent est thread-safe).
		struct PendingHello
		{
			Endpoint endpoint{};
			uint64_t characterKey = 0;
			uint64_t arrivedAtMs = 0;
			/// ETAPE3.1 — poignée de main chiffrée reçue avant l'admission (et donc avant
			/// la clé) : gardée telle quelle et rouverte quand la clé arrive. Vide pour
			/// un Hello en clair.
			std::vector<std::byte> sealedHello;
			/// FIX.2 — clé avec laquelle ce Hello scellé a DÉJÀ échoué à s'ouvrir (personnage
			/// admis, mais Hello scellé avec la clé d'un EnterWorld plus récent dont l'admission
			/// n'est pas encore arrivée du master). DrainPendingHellos ne le rejoue que quand
			/// la clé admise change. Vide : Hello reçu avant toute admission.
			std::optional<engine::network::UdpSessionKey> rejectedWithKey;
		};
		std::vector<PendingHello> m_pendingHellos;
		/// TTL ms d'un Hello en attente. Au-delà, on abandonne (l'admission n'est pas arrivée).
		/// 5 s suffisent largement vs la latence master→shard (typiquement < 100 ms).
		static constexpr uint64_t kPendingHelloTtlMs = 5000u;
		/// ETAPE3.1 — borne totale de la file des Hello en attente (un datagramme scellé
		/// fait au plus 1472 octets : ~1,5 Mo au pire).
		static constexpr size_t kMaxPendingHellos = 1024u;
		/// ETAPE3.1 — poignées de main chiffrées en attente par personnage (sels distincts).
		static constexpr size_t kMaxSealedPendingPerCharacter = 4u;
		/// ETAPE3.1 — Hello en attente par adresse IP source.
		static constexpr size_t kMaxPendingHellosPerAddress = 8u;

		/// TA.3 — délai d'inactivité au-delà duquel un client UDP est considéré déconnecté.
		/// Choisi a 30 s : largement plus que la cadence Input (50 ms a 20 Hz) tout en restant
		/// court pour eviter des nameplates fantomes longtemps apres une deco brutale.
		static constexpr uint64_t kUdpClientIdleTimeoutMs = 30000u;
		/// Dernier tick ou EvictIdleUdpClients a tourne (throttling 1 Hz au lieu de 20 Hz).
		uint32_t m_lastEvictIdleClientsTick = 0;

		/// TA.3c : anti-triche mouvement (speed/teleport) sur les positions reçues en
		/// Input. Détecteur header-only seedé à la config V1 par défaut (7.5 m/s * 1.5,
		/// saut max 50 m). Suit les vrais joueurs sur le thread gameplay.
		anticheat::AntiCheatGameplay m_antiCheat;
		uint64_t m_antiCheatViolations = 0;

		/// TA.4 : pool MySQL pour le pont position (optionnel, possédé par l'appelant). Voir
		/// SetCharacterDbPool / LoadSpawnFromDb.
		db::ConnectionPool* m_characterDbPool = nullptr;
		/// ETAPE2.2 — sauvegardes hors du tick (créée à Init quand un pool DB est
		/// présent ; nullptr sinon). Arrêtée (et vidée) dans Shutdown, avant le pool.
		std::unique_ptr<CharacterSaveQueue> m_characterSaveQueue;
		/// ETAPE2.7 — Hello dont la lecture en base est en cours (tick uniquement).
		std::unordered_map<uint64_t, PendingCharacterLoad> m_pendingCharacterLoads;
		/// ETAPE2.7 — lectures terminées par les threads de la file, reprises par le tick.
		std::mutex m_completedCharacterLoadsMutex;
		std::vector<std::pair<uint64_t, std::shared_ptr<LoadedCharacterData>>> m_completedCharacterLoads;
		/// ETAPE2.4 — compteur des opérations à deux personnages (identifiant unique).
		uint64_t m_characterOperationCounter = 0;
		/// ETAPE1.2 — identifiant de ce shard (config `shard.id`, défaut 1, même clé que le
		/// validateur de tickets) : comparé à `characters.owner_shard_id` avant d'écrire.
		uint32_t m_shardId = 1;

		/// Per-player chat send rate limiting (M29.1).
		engine::net::ChatRateLimiter m_chatRateLimiter;

		/// M29.2: moderation audit file (chat reports + admin actions).
		SecurityAuditLog m_moderationAuditLog;
		bool m_moderationAuditLogReady = false;
		/// M29.2: character keys rejected at handshake after `/ban`.
		/// Phase 3.7.5 — élargi à uint64 (character_id complet).
		std::unordered_set<uint64_t> m_bannedCharacterKeys;

		/// M32.1: friend system (presence tracking + DB-backed requests when ENGINE_HAS_MYSQL).
		FriendSystem m_friendSystem;

		/// M32.2: party system (formation, loot modes, XP sharing).
		PartySystem m_partySystem;

		/// M35.3: direct player-to-player trade sessions + request queue.
		TradeSystem m_tradeSystem;

		/// M36.1: resource node spawner + harvest session manager.
		GatheringSystem m_gatheringSystem;

		/// M36.2: crafting recipes + profession skill manager.
		CraftingSystem m_craftingSystem;
		/// Métiers (17/12/2026) — crafting/professions.json : métiers existants et PNJ maîtres
		/// (validation de l'apprentissage). Vide si le fichier manque : tout apprentissage est refusé.
		engine::crafting::ProfessionCatalog m_professionCatalog;
	};
}
