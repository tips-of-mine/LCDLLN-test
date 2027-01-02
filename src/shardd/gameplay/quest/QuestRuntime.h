#pragma once

#include "src/shared/core/Config.h"
#include "src/shared/network/ReplicationTypes.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace engine::server
{
	/// Supported quest step event types loaded from the JSON definitions.
	/// L'ordre est significatif (transmis au client) : ajouter en fin seulement.
	/// Lot 3 du 08/12/2026 (docs/world/QUETES.md) : types 5 à 12.
	enum class QuestStepType : uint8_t
	{
		Kill = 1,         ///< tuer `mob:<archétype>`
		Collect = 2,      ///< ramasser `item:<id>`
		Talk = 3,         ///< parler à `npc:<id>`
		Enter = 4,        ///< entrer dans `zone:<id>` ou `instance:<modèle>`
		Interact = 5,     ///< actionner `mechanism:<id>` (objet à deux états) ou `object:<id>` (objet de quête)
		Explore = 6,      ///< atteindre `spot:<id>` (point de quête)
		Deliver = 7,      ///< remettre `itemId` × requiredCount à `npc:<id>` (l'objet est retiré du sac)
		Craft = 8,        ///< fabriquer `item:<id>`
		Investigate = 9,  ///< enquête : examiner des indices — crédité par les événements Interact
		Rescue = 10,      ///< sauvetage : libérer un prisonnier — crédité par les événements Interact
		Survive = 11,     ///< rester en vie requiredCount secondes dans `spot:<id>`
		Defend = 12,      ///< tenir `spot:<id>` pendant les vagues de l'étape (`waves`)
		/// Lot 3 bis — mener `escort:<id>` (PNJ ou convoi, world/<monde>/quest_routes.json) au
		/// bout de son trajet. Crédité à l'arrivée (ServerAppQuestRoutes.cpp).
		Escort = 13,
		/// Lot 3 bis — atteindre `spot:<id>` sans que l'alerte générale de la zone gardée
		/// `alertZone` soit donnée (gardes à cône de vision, quest_routes.json).
		Infiltrate = 14,
		/// Lot 4 (10/12/2026) — mission d'une opération multifactions : cible
		/// `operation:<opération>:<mission>` (operations/operations.json). Créditée quand la
		/// mission réussit, la quête échoue quand elle est manquée (ServerAppOperations.cpp).
		Operation = 15
	};

	/// Vrai si une étape de type \p stepType est créditée par un événement de type
	/// \p eventType : même type, ou étape d'enquête / de sauvetage et événement Interact
	/// (ce sont deux habillages de l'interaction). Pur.
	bool QuestStepAcceptsEvent(QuestStepType stepType, QuestStepType eventType);

	/// Runtime status stored for one quest on one player. L'ordre est
	/// significatif (persisté et transmis wire) : ne pas réordonner sans migration.
	enum class QuestStatus : uint8_t
	{
		Locked        = 0,   ///< pré-requis non remplis (interne, non affiché)
		Offered       = 1,   ///< proposée au PNJ giver, pas encore acceptée
		Active        = 2,   ///< acceptée, en cours
		ReadyToTurnIn = 3,   ///< étapes remplies, à rendre (pas encore récompensée)
		Completed     = 4,   ///< rendue + récompensée (terminal)
		/// Lot 3 — échouée (délai dépassé, mort, défense perdue). Terminal pour une quête
		/// unique (décision du propriétaire du 08/12/2026 : « échec définitif ») ; une quête
		/// périodique redevient disponible à sa remise à zéro (ApplyRepeatResets).
		Failed        = 5,
	};

	/// Lot 3 — type d'une quête (classification du document de conception). Affiché dans le
	/// journal ; n'a aucun effet sur les règles. L'ordre est transmis au client : ajouter en fin.
	enum class QuestKind : uint8_t
	{
		Secondary = 0,   ///< défaut (rétro-compatible)
		Main      = 1,
		Group     = 2,
		Faction   = 3,
		Dungeon   = 4,
		Raid      = 5,
		Periodic  = 6,
		Event     = 7,
	};

	/// Lot 3 — pourquoi un personnage ne peut pas accepter une quête. Transmis au client
	/// (quête grisée chez le PNJ, avec la raison) : ajouter en fin seulement.
	enum class QuestEligibility : uint8_t
	{
		Ok            = 0,
		WrongFaction  = 1,
		WrongClass    = 2,
		LevelTooLow   = 3,
		LevelTooHigh  = 4,
		/// Conditions lunaires (12/12/2026) : la lune n'est pas à une phase admise par la quête.
		/// Envoyé au client (liste du PNJ, quête grisée) : valeur figée.
		WrongLunarPhase = 5,
		/// QST-20 (02/01/2027) — ce PNJ donne ses quêtes l'une après l'autre : une autre est en cours
		/// ou passe avant (QuestRuntime::IsHeldByGiverQueue).
		PreviousQuestFirst = 6,
	};

	/// Lot 3 — ce que les conditions d'accès regardent chez un personnage.
	struct QuestPlayerProfile
	{
		std::string_view factionId;   ///< identifiant de faction (characters.faction) ; vide = inconnu
		std::string_view classId;     ///< identifiant de classe (characters.class) ; vide = inconnu
		uint32_t level = 1;
		/// Conditions lunaires (12/12/2026) — phase courante du cycle des portes (0..7,
		/// src/shared/world/LunarCalendar.h) ; 0xFF = inconnue (condition non vérifiée).
		uint8_t lunarPhase = 0xFFu;
	};

	/// Lot 3 — une vague d'une étape de défense.
	struct QuestDefenseWave
	{
		uint32_t archetypeId = 0;
		uint32_t count = 1;
	};

	/// One typed step loaded from the quest definitions JSON.
	struct QuestStepDefinition
	{
		QuestStepType type = QuestStepType::Kill;
		std::string targetId;
		uint32_t requiredCount = 1;
		/// Lot 3 — Deliver : objet à remettre (requiredCount exemplaires). 0 sinon.
		uint32_t itemId = 0;
		/// Lot 3 — Defend : vagues, dans l'ordre. La suivante part quand la précédente est
		/// abattue ou après `waveIntervalSeconds`.
		std::vector<QuestDefenseWave> waves;
		uint32_t waveIntervalSeconds = 25;
		/// Lot 3 bis — Infiltrate : zone gardée (clé `alertZone`, identifiant `zone` des gardes
		/// de quest_routes.json) dont l'alerte générale fait échouer la quête tant que l'étape
		/// n'est pas remplie. Obligatoire pour ce type, vide sinon.
		std::string alertZone;
	};

	/// One reward bundle granted when a quest is completed.
	struct QuestReward
	{
		uint32_t experience = 0;
		uint32_t gold = 0;
		std::vector<ItemStack> items;
	};

	/// EXT-2 — Mode de répétition d'une quête (par quête, choisi dans le JSON).
	/// L'ordre est significatif (mappé depuis le JSON, potentiellement persisté
	/// dans l'éditeur) : ne pas réordonner sans migration.
	enum class QuestRepeatMode : uint8_t
	{
		None       = 0,   ///< quête one-shot classique (défaut, rétro-compatible)
		Repeatable = 1,   ///< re-réalisable immédiatement, sans délai
		Daily      = 2,   ///< re-réalisable au changement de jour UTC
		Weekly     = 3,   ///< re-réalisable au changement de semaine UTC (lundi 00:00)
		Cooldown   = 4,   ///< re-réalisable après `cooldownHours` heures écoulées
	};

	/// One quest definition loaded from the data-driven JSON file.
	struct QuestDefinition
	{
		std::string questId;
		std::string giverId;    ///< PNJ qui propose la quête (même espace que targetId du Talk)
		std::string turnInId;   ///< PNJ où rendre la quête (souvent = giverId)
		std::vector<std::string> prerequisiteQuestIds;
		/// EXT-1 : quêtes mutuellement exclusives. S'engager dans cette quête
		/// (Active/ReadyToTurnIn/Completed) verrouille chacune de ces quêtes, et
		/// réciproquement (exclusion symétrique évaluée au runtime).
		std::vector<std::string> excludedQuestIds;
		std::vector<QuestStepDefinition> steps;
		QuestReward rewards;
		/// EXT-2 — mode de répétition (défaut None = one-shot, rétro-compatible).
		QuestRepeatMode repeatMode = QuestRepeatMode::None;
		/// EXT-2 — délai de réactivation en heures ; pertinent uniquement si
		/// repeatMode == Cooldown (doit alors être > 0 ; ignoré sinon).
		uint32_t cooldownHours = 0;
		/// EXT-2 — si vrai, la quête se termine (Completed) automatiquement dès la
		/// dernière étape complétée, sans retour au PNJ (récompense versée par le
		/// caller ServerApp, pas par QuestRuntime).
		bool autoComplete = false;
		/// EXT-3 — si vrai, le crédit d'étape est propagé aux membres du groupe de
		/// l'acteur à portée (fan-out réalisé côté ServerApp). Défaut false =
		/// quête solo, rétro-compatible.
		bool partyShared = false;
		/// Lot 3 — type affiché (clé JSON `kind`).
		QuestKind kind = QuestKind::Secondary;
		/// Lot 3 — conditions d'accès. Listes vides et bornes à 0 = aucune condition.
		std::vector<std::string> factions;   ///< clé `factions` : identifiants de faction admis
		std::vector<std::string> classes;    ///< clé `classes` : identifiants de classe admis
		uint32_t minLevel = 0;               ///< clé `minLevel`
		uint32_t maxLevel = 0;               ///< clé `maxLevel`
		/// Conditions lunaires (décision du propriétaire du 12/12/2026) — clé `lunarPhases` :
		/// phases du cycle des portes (0 nouvelle lune … 4 pleine lune … 7 dernier croissant)
		/// pendant lesquelles la quête s'accepte. Vide = à toute phase. Une quête déjà acceptée
		/// n'est jamais retirée quand la lune change.
		std::vector<uint8_t> lunarPhases;
		/// Lot 3 — délai (secondes) à partir de l'acceptation ; dépassé, la quête échoue.
		/// 0 = sans délai. Clé `timeLimitSeconds` (objectif « course »).
		uint32_t timeLimitSeconds = 0;
		/// Lot 3 — la mort du personnage fait échouer la quête en cours. Clé `failOnDeath`
		/// (objectif « survie »).
		bool failOnDeath = false;
		/// Lot 3 bis (décision du propriétaire du 09/12/2026 : une escorte ou une infiltration
		/// ratée se retente) — délai (secondes) après un échec au bout duquel la quête est de
		/// nouveau proposée, même non périodique. 0 = échec définitif (règle du lot 3).
		/// Clé `retrySeconds`.
		uint32_t retrySeconds = 0;
	};

	/// Per-player stored quest state required by the server runtime.
	struct QuestState
	{
		std::string questId;
		QuestStatus status = QuestStatus::Locked;
		std::vector<uint32_t> stepProgressCounts;
		/// EXT-2 — ms UTC de la dernière complétion (0 = jamais complétée).
		/// Sert de borne au reset des quêtes répétables/quotidiennes/cooldown.
		uint64_t completedAtEpochMs = 0;
		/// Lot 3 — ms UTC de l'acceptation en cours (0 = jamais acceptée). Origine du délai.
		uint64_t acceptedAtEpochMs = 0;
		/// Lot 3 — ms UTC du dernier échec (0 = jamais). Borne de la remise à zéro d'une
		/// quête périodique échouée.
		uint64_t failedAtEpochMs = 0;
		/// Lot 3 — historique de participation (document de conception §10.3).
		uint32_t completionCount = 0;   ///< réussites (> 0 : première récompense déjà touchée)
		uint32_t failCount = 0;         ///< échecs
		uint32_t abandonCount = 0;      ///< abandons
		uint32_t helpCount = 0;         ///< aides apportées à un groupe après avoir terminé la quête
		/// Lot 3 — jour UTC (UtcDayIndex) de la dernière récompense d'aide ; 0 = jamais.
		uint64_t lastHelpRewardDay = 0;
	};

	/// Lot 3 — une remise d'objet possible à un PNJ (étape Deliver encore incomplète).
	struct QuestDeliveryNeed
	{
		std::string questId;
		size_t stepIndex = 0;
		uint32_t itemId = 0;
		uint32_t missingCount = 0;   ///< exemplaires encore à remettre
	};

	/// One quest state change emitted after sync or progress evaluation.
	struct QuestProgressDelta
	{
		std::string questId;
		QuestStatus status = QuestStatus::Locked;
		std::vector<uint32_t> stepProgressCounts;
		uint32_t rewardExperience = 0;
		uint32_t rewardGold = 0;
		std::vector<ItemStack> rewardItems;
	};

	/// EXT-2 — Index du jour UTC (minuit UTC comme borne). Pur/testable.
	/// \param ms horodatage en ms depuis l'epoch Unix (UTC).
	uint64_t UtcDayIndex(uint64_t ms);

	/// EXT-2 — Index de la semaine UTC alignée sur lundi 00:00 UTC. Pur/testable.
	/// Le jour epoch 0 (1970-01-01) est un jeudi ; `+3` décale l'origine pour que
	/// chaque semaine démarre le lundi.
	/// \param ms horodatage en ms depuis l'epoch Unix (UTC).
	uint64_t UtcWeekIndex(uint64_t ms);

	/// EXT-2 — Vrai si une quête `Completed` doit redevenir disponible selon son
	/// mode de répétition. Fonction pure (aucune horloge interne : `nowMs` injecté),
	/// donc testable unitairement.
	/// \param mode mode de répétition de la définition.
	/// \param cooldownHours délai en heures (pertinent uniquement en mode Cooldown).
	/// \param completedAtMs ms UTC de la dernière complétion (0 = jamais).
	/// \param nowMs ms UTC courantes (injectées par le caller).
	bool ShouldRepeatReset(QuestRepeatMode mode, uint32_t cooldownHours,
		uint64_t completedAtMs, uint64_t nowMs);

	/// Lot 3 — conditions d'accès de \p def pour \p profile. Pur. L'ordre des contrôles
	/// (faction, classe, niveau, puis phase de lune — 12/12/2026) fixe la raison affichée
	/// quand plusieurs échouent. Une phase inconnue (0xFF) ne bloque pas.
	QuestEligibility CheckQuestEligibility(const QuestDefinition& def, const QuestPlayerProfile& profile);

	/// Lot 3 — nom lisible d'un type de quête (journaux, clé JSON `kind`).
	const char* GetQuestKindName(QuestKind kind);

	/// Return a readable name for one quest step type.
	const char* GetQuestStepTypeName(QuestStepType type);

	/// Return a readable name for one quest status.
	const char* GetQuestStatusName(QuestStatus status);

	/// Server-side quest runtime: JSON loading, prerequisite sync and progress evaluation.
	class QuestRuntime final
	{
	public:
		/// Capture the config used to resolve the quest JSON content path.
		explicit QuestRuntime(const engine::core::Config& config);

		/// Emit shutdown logs when the quest runtime is destroyed.
		~QuestRuntime();

		/// Load the JSON quest definitions and validate the schema.
		bool Init();

		/// Release every loaded quest definition and emit shutdown logs.
		void Shutdown();

		/// Ensure one player's quest state table matches the loaded quest definitions.
		bool SyncQuestStates(std::vector<QuestState>& states, std::vector<QuestProgressDelta>& outDeltas) const;

		/// Apply one authoritative quest event and emit deltas for every changed quest.
		/// EXT-3 — \p onlyPartyShared : si true, ignore toute définition dont
		/// `!partyShared` (crédit réservé aux quêtes partagées en groupe, pour le
		/// fan-out aux coéquipiers). Défaut false = comportement historique
		/// (toutes les quêtes Active matchantes avancent).
		bool ApplyEvent(
			std::vector<QuestState>& states,
			QuestStepType eventType,
			std::string_view targetId,
			uint32_t amount,
			std::vector<QuestProgressDelta>& outDeltas,
			bool onlyPartyShared = false) const;

		/// Find one quest definition by id, or return `nullptr` when it is absent.
		const QuestDefinition* FindQuestDefinition(std::string_view questId) const;

		/// ADM.7 — toutes les définitions chargées (commandes /gmquest, /questsearch).
		const std::vector<QuestDefinition>& Definitions() const { return m_definitions; }

		/// Vrai si \p state peut être accepté au PNJ \p giverTargetId : quête Offered
		/// et \p giverTargetId == def.giverId. Pur, sans effet de bord.
		bool CanAccept(const QuestState& state, const QuestDefinition& def, std::string_view giverTargetId) const;

		/// Vrai si \p state peut être rendu au PNJ \p npcTargetId : quête ReadyToTurnIn
		/// et \p npcTargetId == def.turnInId. Pur, sans effet de bord.
		bool CanTurnIn(const QuestState& state, const QuestDefinition& def, std::string_view npcTargetId) const;

		/// Lot 3 — passe \p state à Active pour \p def : compteurs à zéro, heure d'acceptation.
		/// L'appelant a déjà vérifié CanAccept, les exclusions et CheckQuestEligibility.
		void MarkAccepted(QuestState& state, const QuestDefinition& def, uint64_t nowMs) const;

		/// Lot 3 — passe \p state à Completed : heure et compteur de réussite. \return vrai si
		/// c'est la PREMIÈRE réussite du personnage (récompense de première réalisation).
		bool MarkCompleted(QuestState& state, uint64_t nowMs) const;

		/// Lot 3 — fait échouer la quête \p questId si elle est en cours (Active ou
		/// ReadyToTurnIn). Ajoute son delta à \p outDeltas. \return vrai si elle a échoué.
		bool FailQuest(std::vector<QuestState>& states, std::string_view questId, uint64_t nowMs,
			std::vector<QuestProgressDelta>& outDeltas) const;

		/// Lot 3 — abandon par le joueur : la quête en cours revient « proposée », progression
		/// perdue, abandon compté. Une quête terminée ou échouée ne s'abandonne pas.
		/// \return vrai si elle a été abandonnée.
		bool AbandonQuest(std::vector<QuestState>& states, std::string_view questId,
			std::vector<QuestProgressDelta>& outDeltas) const;

		/// Lot 3 — fait échouer les quêtes Active dont le délai (`timeLimitSeconds`) est dépassé
		/// à \p nowMs. \return vrai si au moins une a échoué.
		bool ApplyTimeouts(std::vector<QuestState>& states, uint64_t nowMs,
			std::vector<QuestProgressDelta>& outDeltas) const;

		/// Lot 3 — mort du personnage : fait échouer ses quêtes Active marquées `failOnDeath`.
		bool ApplyDeath(std::vector<QuestState>& states, uint64_t nowMs,
			std::vector<QuestProgressDelta>& outDeltas) const;

		/// Lot 3 — secondes restantes avant l'échec par délai ; 0 si la quête n'a pas de délai,
		/// n'est pas Active, ou si le délai est écoulé.
		uint32_t RemainingSeconds(const QuestDefinition& def, const QuestState& state, uint64_t nowMs) const;

		/// Lot 3 — remises d'objet possibles au PNJ \p npcTargetId (étapes Deliver incomplètes
		/// des quêtes Active). L'appelant retire les objets du sac puis appelle ApplyStepCredit.
		std::vector<QuestDeliveryNeed> CollectDeliveries(const std::vector<QuestState>& states,
			std::string_view npcTargetId) const;

		/// Lot 3 — crédite \p amount à l'étape \p stepIndex de la quête Active \p questId, sans
		/// passer par un événement (remise d'objet). Même suite que ApplyEvent (quête prête à
		/// rendre ou terminée, déblocages). \return vrai si quelque chose a changé.
		bool ApplyStepCredit(std::vector<QuestState>& states, std::string_view questId, size_t stepIndex,
			uint32_t amount, std::vector<QuestProgressDelta>& outDeltas) const;

		/// Lot 3 bis — vrai si le personnage a une quête Active dont une étape Infiltrate
		/// incomplète dépend de la zone gardée \p alertZone (il y est « en infiltration »).
		bool HasOpenInfiltration(const std::vector<QuestState>& states, std::string_view alertZone) const;

		/// Lot 3 bis — alerte générale dans \p alertZone : fait échouer chaque quête Active
		/// dont une étape Infiltrate incomplète dépend de cette zone. \return vrai si une
		/// quête au moins a échoué (deltas ajoutés à \p outDeltas).
		bool FailInfiltrations(std::vector<QuestState>& states, std::string_view alertZone, uint64_t nowMs,
			std::vector<QuestProgressDelta>& outDeltas) const;

		/// Lot 3 bis — fait échouer chaque quête Active qui a une étape incomplète de type
		/// \p stepType visant \p targetId (escorte perdue). \return vrai si une quête a échoué.
		bool FailQuestsWithOpenStep(std::vector<QuestState>& states, QuestStepType stepType, std::string_view targetId,
			uint64_t nowMs, std::vector<QuestProgressDelta>& outDeltas) const;

		/// Lot 3 — vrai si le personnage a une quête Active avec une étape incomplète de type
		/// \p stepType visant \p targetId (ex. savoir s'il participe à une défense).
		bool HasOpenStep(const std::vector<QuestState>& states, QuestStepType stepType,
			std::string_view targetId) const;

		/// Lot 3 — aide après réussite (document de conception §10.4, décision du 08/12/2026 :
		/// 25 % de l'expérience, une fois par jour et par quête). Si \p state est Completed et
		/// que la récompense d'aide n'a pas été touchée le jour UTC de \p nowMs : compte l'aide,
		/// note le jour, \return vrai (l'appelant verse la part d'expérience).
		bool TryConsumeHelpReward(QuestState& state, uint64_t nowMs) const;

		/// Retourne le bundle de récompense à verser au turn-in (jamais nul).
		const QuestReward* TakeRewardOnTurnIn(const QuestDefinition& def) const;

		/// EXT-2 — Rejoue les resets temporels des quêtes répétables/quotidiennes/
		/// cooldown. Pour chaque \p state `Completed` dont la définition a
		/// `repeatMode != None` et `ShouldRepeatReset(...) == true` : statut remis à
		/// `Locked`, `stepProgressCounts` remis à zéro (taille = def.steps.size()),
		/// un `QuestProgressDelta` (Locked + compteurs zéro) ajouté à \p outDeltas.
		/// À appeler AVANT `SyncQuestStates` (qui repromeut alors le Locked à
		/// Offered dans la même passe). \param nowMs ms UTC courantes (injectées).
		/// \return true si au moins un état a changé.
		bool ApplyRepeatResets(std::vector<QuestState>& states, uint64_t nowMs,
			std::vector<QuestProgressDelta>& outDeltas) const;

		/// QST-20 (décision du propriétaire du 02/01/2027, pour TOUS les donneurs) — vrai si \p def doit
		/// attendre son tour chez son PNJ : une autre de ses quêtes est en cours, ou une quête
		/// placée avant dans quest_definitions.json est acceptable et n'a jamais été réussie.
		/// Une quête que le joueur ne peut pas prendre (niveau, faction, prérequis, échec définitif)
		/// ne retient pas les suivantes. Les quêtes de groupe, de donjon, de raid, périodiques et
		/// d'évènement sont hors de la file : un joueur seul y resterait bloqué. Pur.
		bool IsHeldByGiverQueue(const std::vector<QuestState>& states, const QuestDefinition& def,
			const QuestPlayerProfile& profile) const;

		/// EXT-1 — Vrai si \p def est actuellement bloquée par exclusion mutuelle
		/// pour ce joueur : soit (a) une quête listée dans `def.excludedQuestIds`
		/// est engagée, soit (b) une autre définition dont `excludedQuestIds`
		/// contient `def.questId` est engagée (symétrie : l'exclusion déclarée d'un
		/// seul côté bloque les deux). Pur, sans effet de bord.
		bool IsBlockedByExclusion(const std::vector<QuestState>& states, const QuestDefinition& def) const;

	private:
		/// Load every quest definition from the configured JSON content file.
		bool LoadDefinitions();

		/// EXT-1 — Vrai si le joueur a un état pour \p questId dont le statut est
		/// « engagé » (∈ {Active, ReadyToTurnIn, Completed, Failed}). Offered et Locked ne
		/// comptent pas : voir une quête proposée n'engage pas encore. Une quête échouée
		/// reste un choix fait (lot 3).
		bool IsQuestEngaged(const std::vector<QuestState>& states, const std::string& questId) const;

		/// Lot 3 — suite commune à ApplyEvent et ApplyStepCredit quand la quête \p state a
		/// progressé : delta, puis ReadyToTurnIn ou Completed (autoComplete) si tout est rempli.
		void EmitProgress(const QuestDefinition& definition, QuestState& state,
			std::vector<QuestProgressDelta>& outDeltas) const;

		engine::core::Config m_config;
		std::string m_questDefinitionsRelativePath;
		std::vector<QuestDefinition> m_definitions;
		bool m_initialized = false;
	};
}
