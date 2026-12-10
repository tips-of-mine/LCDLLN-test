#pragma once

// Cartes instanciées (quêtes et raids) — annuaire des instances d'un shard.
// Décisions du propriétaire du 02/12/2026 (lore v1.0.146) :
//   - une carte de quête ou de raid (« modèle ») est jouée en autant d'EXEMPLAIRES que de
//     groupes qui y entrent : un même groupe partage un exemplaire, deux groupes ne se
//     croisent jamais ; un joueur seul a son propre exemplaire ;
//   - un exemplaire DÉMARRE à l'entrée de son premier joueur ;
//   - SUCCÈS (condition du modèle) ou ÉCHEC (minuterie, succès d'un groupe rival dans la
//     « contre-quête », action interdite réussie par le boss) : les joueurs présents sont
//     renvoyés devant la porte d'entrée 15 s plus tard, puis l'exemplaire est détruit ;
//   - plus aucun joueur dedans : l'exemplaire meurt au bout de 10 min ; s'il est mort, le
//     groupe qui revient repart de zéro, avec les mêmes conditions ;
//   - capacité maximale par modèle (salle des Échos : 10 joueurs) ; aucun verrou de raid.
//
// Module PUR (aucune dépendance réseau ni ServerApp) : le shard lui signale les entrées,
// les sorties et les événements de jeu, puis applique ce que renvoie Tick (renvois devant
// la porte, destructions). Testé seul (instance_directory_tests). Pas thread-safe :
// thread de tick du shard.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace engine::core { class Config; }

namespace engine::server
{
	/// Condition d'échec d'un modèle d'instance.
	struct InstanceFailTrigger
	{
		enum class Type : uint8_t
		{
			Timer = 1,        ///< durée maximale (\ref seconds) depuis le démarrage, ou depuis \ref afterEvent
			RivalSuccess = 2, ///< un exemplaire du modèle \ref rivalTemplate a réussi (contre-quête)
			BossEvent = 3,    ///< le shard a signalé l'événement \ref event (action interdite du boss)
		};
		Type type = Type::Timer;
		uint32_t seconds = 0;      ///< Timer : durée (s), 0 = ignoré
		/// Timer (décision du 07/12/2026) : la minuterie ne part qu'à la première occurrence de
		/// cet événement dans l'exemplaire (ex. "enter:arene" : entrée dans l'arène du boss).
		/// Vide : elle part au démarrage de l'exemplaire. Clé `after_event`.
		std::string afterEvent;
		std::string rivalTemplate; ///< RivalSuccess : identifiant du modèle rival
		std::string event;         ///< BossEvent : identifiant d'événement (ex. "gardien_echos:cri")
	};

	/// Objectif compté d'un modèle (boîte à outils, 06/12/2026) : « tuer 12 spectres ». Chaque
	/// occurrence de \ref event dans un exemplaire en cours avance le compteur, jusqu'à
	/// \ref count. Clé `objectives` du modèle : [{ "event", "count", "label" }].
	struct InstanceObjective
	{
		std::string event;   ///< événement de jeu compté (ex. "kill:171")
		uint32_t count = 1;  ///< occurrences demandées (1..9999)
		std::string label;   ///< libellé affiché au joueur (ex. "Spectres des Échos")
	};

	/// Lot 5 (10/12/2026) — difficulté d'un modèle (clé `difficulties` : [{ "id", "label",
	/// "health", "damage", "xp", "timer", "loot_rolls", "min_level", "exploit": { "code",
	/// "title" } }]). La difficulté « normal » (indice 0, tous coefficients à 1) existe
	/// toujours sans être déclarée : le lieu, les créatures et les objectifs sont ceux du
	/// modèle, seule leur force change.
	struct InstanceDifficulty
	{
		std::string id = "normal";  ///< identifiant stable ("normal", "heroic", "mythic")
		std::string label = "normale"; ///< libellé affiché au joueur ("héroïque")
		float healthMult = 1.0f;    ///< vie des créatures de l'exemplaire (0,1 à 50)
		float damageMult = 1.0f;    ///< dégâts de leurs coups (0,1 à 50)
		float xpMult = 1.0f;        ///< expérience qu'elles donnent (0 à 50)
		float timerMult = 1.0f;     ///< durée des minuteries d'échec (0,1 à 10)
		uint32_t extraLootRolls = 0; ///< tirages de butin en plus à chaque coffre (0 à 5)
		uint32_t minLevel = 0;      ///< niveau requis pour OUVRIR l'exemplaire (0 = aucun)
		/// Exploit propre à cette difficulté (même règle que celui du modèle). Vide : aucun.
		std::string exploitCode;
		std::string exploitTitle;
	};

	/// Modèle d'instance (une entrée de world/instances/instance_templates.json).
	struct InstanceTemplate
	{
		std::string id;          ///< identifiant stable (ex. "salle_echos")
		std::string name;        ///< nom affiché (journaux, messages)
		std::string world;       ///< carte générée de l'intérieur (dossier world/<world>/)
		uint32_t capacity = 5;   ///< joueurs au plus dans un exemplaire
		double entryX = 0.0, entryY = 0.0, entryZ = 0.0; ///< arrivée dans la carte du modèle (m)
		float entryYawDeg = 0.0f;
		/// Arrivée connue (clé `entry` du modèle ou world/<world>/instance_entries.json,
		/// GÉNÉRÉ par tools/world_gen). Un modèle sans arrivée n'admet personne.
		bool hasEntry = false;
		std::string successEvent; ///< événement de jeu qui vaut succès (ex. "kill:gardien_echos")
		std::vector<InstanceFailTrigger> failTriggers;
		/// Objectifs comptés, affichés aux joueurs (au plus 8). Vide : aucun décompte.
		std::vector<InstanceObjective> objectives;
		/// Clé `objectives_required`. Faux (défaut) : les objectifs sont un défi facultatif,
		/// le succès reste fixé par \ref successEvent. Vrai : le succès exige TOUS les objectifs
		/// atteints, plus \ref successEvent s'il est renseigné (dans n'importe quel ordre).
		bool objectivesRequired = false;
		/// Exploit débloqué pour les joueurs présents quand l'exemplaire réussit avec tous
		/// ses objectifs atteints (clés `exploit.code` et `exploit.title`). Vide : aucun.
		std::string exploitCode;
		std::string exploitTitle;
		/// Lot 5 — difficultés jouables, « normal » en tête (jamais vide après lecture).
		std::vector<InstanceDifficulty> difficulties{ InstanceDifficulty{} };
		/// Lot 4 (10/12/2026) — clé `shared` : exemplaire PARTAGÉ. Tous les groupes, quelle
		/// que soit leur faction, rejoignent le même exemplaire vivant (contre-donjon,
		/// opération) au lieu d'en ouvrir un par groupe. La capacité reste celle du modèle.
		bool shared = false;
	};

	/// Issue d'un exemplaire.
	enum class InstanceOutcome : uint8_t
	{
		Running = 0,
		Succeeded = 1,
		Failed = 2,
	};

	/// Un exemplaire vivant.
	struct InstanceInfo
	{
		uint32_t instanceId = 0;   ///< 1..kMaxInstanceId, unique parmi les exemplaires vivants
		std::string templateId;
		uint64_t groupKey = 0;     ///< KeyForParty / KeyForSolo ; kSharedKey si modèle partagé
		/// Lot 5 — indice de la difficulté dans InstanceTemplate::difficulties, fixé à
		/// l'ouverture par le premier joueur (les suivants rejoignent sans la changer).
		uint8_t difficulty = 0;
		uint64_t startedAtMs = 0;
		InstanceOutcome outcome = InstanceOutcome::Running;
		std::string outcomeReason; ///< "success", "timer", "rival:<modèle>", "boss:<événement>"
		uint64_t closeAtMs = 0;    ///< succès ou échec : renvoi et destruction à cette heure
		std::optional<uint64_t> emptySinceMs; ///< plus aucun joueur depuis
		std::unordered_set<uint64_t> players; ///< personnages présents (character_id)
		/// Avancement de chaque objectif du modèle (même ordre, borné par son \c count).
		std::vector<uint32_t> objectiveProgress;
		bool successEventSeen = false; ///< successEvent du modèle déjà survenu (objectifs exigés)
		/// Heure de départ (ms) de chaque condition d'échec du modèle (même ordre) ; 0 = minuterie
		/// pas encore partie (elle attend son `after_event`). Sans objet hors minuteries.
		std::vector<uint64_t> timerStartMs;
	};

	/// Résultat d'une demande d'entrée.
	enum class InstanceEnterOutcome : uint8_t
	{
		Admitted = 0,        ///< \ref InstanceEnterResult::instanceId à rejoindre
		UnknownTemplate = 1, ///< modèle absent de l'annuaire
		Full = 2,            ///< exemplaire du groupe complet (capacité du modèle)
		Closing = 3,         ///< exemplaire du groupe terminé, renvoi en cours (15 s)
		NoSlot = 4,          ///< plus d'identifiant libre (kMaxInstanceId exemplaires vivants)
	};

	struct InstanceEnterResult
	{
		InstanceEnterOutcome outcome = InstanceEnterOutcome::UnknownTemplate;
		uint32_t instanceId = 0;
		bool created = false; ///< vrai si l'exemplaire vient de démarrer (premier joueur)
	};

	/// Ce que le shard doit appliquer après un Tick.
	struct InstanceTickResult
	{
		/// Fin d'exemplaire (succès ou échec, 15 s écoulées) : joueurs à renvoyer devant la porte.
		struct Eject
		{
			uint32_t instanceId = 0;
			std::string templateId;
			InstanceOutcome outcome = InstanceOutcome::Running;
			std::vector<uint64_t> players;
		};
		/// Exemplaire dont l'issue vient d'être fixée (à annoncer aux joueurs présents).
		struct Decided
		{
			uint32_t instanceId = 0;
			InstanceOutcome outcome = InstanceOutcome::Running;
			std::string reason;
			/// Succès avec tous les objectifs du modèle atteints (au moins un objectif) :
			/// l'exploit du modèle est à débloquer pour les joueurs présents.
			bool objectivesComplete = false;
		};
		std::vector<Decided> decided;
		std::vector<Eject> ejects;
		std::vector<uint32_t> destroyed; ///< exemplaires détruits (zones à libérer)
		/// Exemplaires dont un objectif vient d'avancer (décompte à renvoyer aux joueurs présents).
		std::vector<uint32_t> progressed;
	};

	class InstanceDirectory final
	{
	public:
		/// Délai entre l'issue (succès ou échec) et le renvoi des joueurs (décision : 15 s).
		static constexpr uint64_t kCloseDelayMs = 15'000u;
		/// Durée de vie d'un exemplaire sans joueur (décision : 10 min).
		static constexpr uint64_t kEmptyLifetimeMs = 10u * 60u * 1000u;
		/// Plus grand identifiant d'exemplaire (plage de zones réservée, voir ZoneIdOf).
		static constexpr uint32_t kMaxInstanceId = 999'999u;
		/// Base des identifiants de zone des exemplaires : plage disjointe de celles des cartes
		/// en cellules (Royaumes [1 000 000, 2 000 000[, Enfers [2 000 000, 3 000 000[).
		static constexpr uint32_t kInstanceZoneIdBase = 10'000'000u;

		/// Lot 4 — clé unique des exemplaires partagés (aucun groupe ni joueur ne la porte :
		/// un identifiant de groupe vaut au moins 1, une clé de joueur seul a le bit 63).
		static constexpr uint64_t kSharedKey = 0u;
		/// Lot 5 — séparateur de la difficulté dans un identifiant de modèle transporté
		/// entre shards ("salle_echos@heroic") : le relais du master reste inchangé.
		static constexpr char kDifficultySeparator = '@';
		/// Compose l'identifiant transporté (modèle seul si \p difficultyId est vide ou "normal").
		static std::string JoinDifficulty(std::string_view templateId, std::string_view difficultyId);
		/// Découpe un identifiant transporté : rend le modèle, \p outDifficultyId reçoit la
		/// difficulté ("" si absente).
		static std::string_view SplitDifficulty(std::string_view wireId, std::string_view& outDifficultyId);
		/// Indice de la difficulté \p difficultyId de \p tpl, ou 0 (normal) si elle est
		/// vide ou inconnue du modèle.
		static uint8_t DifficultyIndex(const InstanceTemplate& tpl, std::string_view difficultyId);
		/// Difficulté d'indice \p index de \p tpl (repli sur « normal » si hors bornes).
		static const InstanceDifficulty& DifficultyAt(const InstanceTemplate& tpl, uint8_t index);
		/// Difficulté de l'exemplaire \p instanceId, ou nullptr s'il n'existe pas.
		const InstanceDifficulty* DifficultyOfInstance(uint32_t instanceId) const;

		/// Clé d'exemplaire d'un groupe (identifiant de groupe du serveur, > 0).
		static uint64_t KeyForParty(uint64_t partyId) { return partyId; }
		/// Clé d'exemplaire d'un joueur seul (bit 63 : jamais confondue avec un groupe).
		static uint64_t KeyForSolo(uint64_t characterId) { return characterId | (1ull << 63); }
		/// Identifiant de zone d'un exemplaire (grille d'intérêt propre : isolement).
		static uint32_t ZoneIdOf(uint32_t instanceId) { return kInstanceZoneIdBase + instanceId; }
		/// Exemplaire d'une zone, ou 0 si \p zoneId n'est pas une zone d'exemplaire.
		static uint32_t InstanceIdOfZone(uint32_t zoneId)
		{
			return (zoneId > kInstanceZoneIdBase && zoneId <= kInstanceZoneIdBase + kMaxInstanceId)
				? zoneId - kInstanceZoneIdBase : 0u;
		}

		/// Ajoute les modèles d'un texte instance_templates.json (schema_version 1). Les entrées sans
		/// identifiant, sans carte ou de capacité nulle sont ignorées (citées dans \p outWarning).
		/// \return false (rien ajouté) si JSON invalide ou version inattendue.
		bool AddTemplatesFromText(std::string_view json, std::string& outError, std::string& outWarning);
		/// Arrivées d'un texte instance_entries.json (schema_version 1, GÉNÉRÉ par
		/// tools/world_gen) : chaque entrée { template, x, y, z, yaw_deg } fixe l'arrivée du
		/// modèle de même identifiant dont la carte vaut "world". Entrée sans modèle : citée
		/// dans \p outWarning. \return false si JSON invalide ou version inattendue.
		bool AddEntriesFromText(std::string_view json, std::string& outError, std::string& outWarning);
		/// Charge `world/instances/instance_templates.json` depuis `paths.content` (remplace les
		/// modèles), puis `world/<world>/instance_entries.json` de chaque carte de modèle.
		/// Fichier absent : aucun modèle (ou aucune arrivée), pas d'erreur (cité dans
		/// \p outWarning). Un modèle resté sans arrivée est cité dans \p outWarning.
		bool LoadTemplates(const engine::core::Config& config, std::string& outError, std::string& outWarning);

		const InstanceTemplate* FindTemplate(std::string_view id) const;
		size_t TemplateCount() const { return m_templates.size(); }
		/// Modèle d'indice \p i (\pre i < TemplateCount()).
		const InstanceTemplate& TemplateAt(size_t i) const { return m_templates[i]; }

		/// Un joueur entre : rejoint l'exemplaire vivant de \p groupKey pour \p templateId, ou
		/// en démarre un (modèle sans arrivée : UnknownTemplate). Un joueur déjà inscrit ailleurs en est d'abord retiré.
		/// \p difficulty (lot 5) ne sert qu'à l'OUVERTURE : un exemplaire vivant du groupe est
		/// rejoint tel quel, quelle que soit sa difficulté. Modèle partagé (lot 4) : \p groupKey
		/// est ignoré, tous rejoignent le même exemplaire.
		InstanceEnterResult Enter(std::string_view templateId, uint64_t groupKey, uint64_t characterId, uint64_t nowMs,
			uint8_t difficulty = 0);
		/// Un joueur sort (porte de sortie, déconnexion, renvoi) : l'exemplaire vide commence
		/// son compte à rebours de kEmptyLifetimeMs. Sans effet si le joueur n'y est pas.
		void Leave(uint32_t instanceId, uint64_t characterId, uint64_t nowMs);
		/// Événement de jeu dans un exemplaire en cours : avance les objectifs qui le comptent
		/// (exemplaire cité dans InstanceTickResult::progressed au prochain Tick), vaut succès
		/// s'il est le successEvent du modèle (ou s'il complète des objectifs exigés), échec
		/// s'il vaut l'événement d'un déclencheur BossEvent. Sinon sans effet.
		void ReportEvent(uint32_t instanceId, std::string_view event, uint64_t nowMs);

		/// Fait avancer le temps : minuteries, succès des rivaux, renvois 15 s après l'issue,
		/// destruction des exemplaires vides depuis 10 min. À appeler à chaque tick du shard.
		InstanceTickResult Tick(uint64_t nowMs);

		const InstanceInfo* Find(uint32_t instanceId) const;
		/// Lot 5 — vrai si un exemplaire vivant de \p templateId existe pour \p groupKey
		/// (kSharedKey pour un modèle partagé) : y entrer le REJOINT, sans rien ouvrir.
		bool HasLive(std::string_view templateId, uint64_t groupKey) const;
		/// Vrai si le modèle a au moins un objectif et que \p inst les a tous atteints.
		static bool ObjectivesComplete(const InstanceTemplate& tpl, const InstanceInfo& inst);
		/// Exemplaire où se trouve \p characterId, ou 0.
		uint32_t InstanceOfPlayer(uint64_t characterId) const;
		size_t LiveCount() const { return m_live.size(); }

	private:
		/// Fixe l'issue d'un exemplaire en cours (une seule fois) et programme son renvoi.
		void Decide(InstanceInfo& inst, InstanceOutcome outcome, std::string reason, uint64_t nowMs);
		uint32_t AllocateId();

		std::vector<InstanceTemplate> m_templates;
		std::unordered_map<uint32_t, InstanceInfo> m_live;
		std::unordered_map<uint64_t, uint32_t> m_playerInstance; ///< character_id -> exemplaire
		std::vector<InstanceTickResult::Decided> m_pendingDecided; ///< issues fixées hors Tick
		std::vector<uint32_t> m_pendingProgress; ///< exemplaires dont un objectif a avancé hors Tick
		uint32_t m_nextId = 1;
	};
}
