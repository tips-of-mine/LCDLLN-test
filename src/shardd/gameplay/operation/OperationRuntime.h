#pragma once
// Lot 4 (10/12/2026) — OPÉRATIONS MULTIFACTIONS (document de conception du propriétaire
// du 07/12/2026, docs/world/QUETES_DONJONS.md §1 ; mode d'emploi : docs/world/OPERATIONS.md).
//
// Une opération réunit, autour d'un même événement, les MISSIONS de plusieurs factions.
// Chaque mission a ses propres conditions de réussite et d'échec : plusieurs peuvent
// réussir. L'objet disputé est UNIQUE et suivi par le serveur. Une opération a une durée
// maximale, puis un temps de repos avant de se tenir de nouveau.
//
// Côté joueur, une mission EST une quête (quests/quest_definitions.json) dont l'étape est
// de type `operation`, de cible `operation:<opération>:<mission>` : la faction se lit dans
// la clé `factions` de la quête ; accepter la quête, c'est accepter la mission, et ne pas
// la prendre n'est pas un échec. Le journal, le suivi, les récompenses, l'historique de
// participation et la nouvelle tentative après un échec (`retrySeconds`) sont ceux du
// moteur de quêtes : ce module ne les refait pas.
//
// Trois buts de mission :
//   deliver : porter l'objet dans la zone de livraison de la mission. La première
//             livraison clôt l'opération : les autres missions encore ouvertes échouent.
//   hold    : garder l'objet en main `hold_seconds` secondes, cumulées entre les membres
//             de la mission. Réussit aussitôt le compte atteint ; l'opération continue.
//   deny    : empêcher toute livraison : réussit si la durée s'écoule sans livraison.
//
// L'objet : posé à son point de repos au départ ; un participant le prend, le porte au
// plus `carry_seconds` (il lui échappe alors et tombe à ses pieds), ne peut le reprendre
// qu'après `repick_seconds` (on se relaie, et un rival peut le ramasser : la règle tient
// lieu d'affrontement, le jeu n'ayant pas besoin de combat entre joueurs pour cela) ; un
// objet resté à terre `return_seconds` retourne à son point de repos.
//
// Fichier lu par le SEUL shard : game/data/operations/operations.json
//   { "schema_version": 1,
//     "operations": [ { "id": "epreuve_reliquaire", "name": "Le reliquaire disputé",
//         "world": "royaumes", "area_spot": "epreuve_reliquaire",
//         "object": { "archetype": 184, "name": "le reliquaire" },
//         "duration_seconds": 600, "cooldown_seconds": 300,
//         "carry_seconds": 20, "repick_seconds": 20, "return_seconds": 45,
//         "missions": [
//           { "id": "aube", "label": "…", "goal": "deliver", "delivery_spot": "epreuve_cairn_aube" },
//           { "id": "veille", "label": "…", "goal": "hold", "hold_seconds": 60 } ] } ] }
// `area_spot` et `delivery_spot` sont des points de quête de la carte (GÉNÉRÉS par
// tools/world_gen dans world/<monde>/quest_spots.json) : le shard en tire les positions.
//
// Module pur : aucun accès réseau ni au disque, testé par operation_runtime_tests.

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace engine::server
{
	/// But d'une mission d'opération.
	enum class OperationGoal : uint8_t
	{
		Deliver = 0, ///< porter l'objet dans la zone de livraison de la mission
		Hold = 1,    ///< garder l'objet en main un temps cumulé
		Deny = 2,    ///< empêcher toute livraison jusqu'à la fin
	};

	/// Une mission : la part d'une faction (ou d'un camp) dans l'opération.
	struct OperationMissionDef
	{
		std::string id;           ///< identifiant stable, unique dans l'opération ("aube")
		std::string label;        ///< libellé affiché au joueur dans le suivi
		OperationGoal goal = OperationGoal::Deliver;
		std::string deliverySpot; ///< Deliver : point de quête de la zone de livraison
		uint32_t holdSeconds = 0; ///< Hold : secondes à cumuler (1 à 3600)
		// --- Résolu par le shard au chargement (quest_spots.json), Deliver seulement.
		double deliveryX = 0.0;
		double deliveryZ = 0.0;
		float deliveryRadiusM = 0.0f;
	};

	/// Une opération.
	struct OperationDef
	{
		std::string id;                    ///< identifiant stable ("epreuve_reliquaire")
		std::string name;                  ///< nom affiché
		std::string world;                 ///< carte ("royaumes", "enfers", "lune")
		std::string areaSpot;              ///< point de quête : repos de l'objet et rayon de l'aire
		uint32_t objectArchetypeId = 0;    ///< objet mobile posé là où l'objet repose
		std::string objectName;            ///< nom de l'objet dans les messages ("le reliquaire")
		uint32_t durationSeconds = 600;    ///< durée maximale (30 à 7200)
		uint32_t cooldownSeconds = 300;    ///< repos entre deux tenues (0 à 86400)
		uint32_t carrySeconds = 20;        ///< port continu au plus (3 à 600)
		uint32_t repickSeconds = 20;       ///< délai avant de reprendre l'objet soi-même (0 à 600)
		uint32_t returnSeconds = 45;       ///< objet à terre : retour au repos après (5 à 3600)
		std::vector<OperationMissionDef> missions; ///< 1 à kMaxMissions

		/// Indice de la mission \p missionId, ou OperationCatalog::kNone.
		size_t MissionIndexOf(std::string_view missionId) const;
	};

	/// Cible de l'étape de quête d'une mission : "operation:<opération>:<mission>".
	std::string OperationQuestTarget(std::string_view operationId, std::string_view missionId);
	/// Préfixe des cibles d'étape et de la cible de dialogue de l'objet ("operation:").
	inline constexpr std::string_view kOperationTargetPrefix = "operation:";

	/// Table des opérations (immuable après chargement).
	class OperationCatalog final
	{
	public:
		static constexpr size_t kNone = static_cast<size_t>(-1);
		static constexpr int kMaxOperations = 64;
		static constexpr int kMaxMissions = 8;

		/// Ajoute les opérations d'un texte operations.json (schema_version 1). Une opération
		/// sans identifiant, sans carte, sans point d'aire, sans objet ou sans mission valide,
		/// ou d'identifiant déjà connu, est ignorée et citée dans \p outWarning ; de même une
		/// mission sans identifiant, en double, de but inconnu, ou dont le but manque de sa
		/// donnée (zone de livraison, durée à tenir).
		/// \return false (rien ajouté) si JSON invalide ou version inattendue.
		bool AddFromText(std::string_view json, std::string& outError, std::string& outWarning);

		void Clear() { m_defs.clear(); }
		size_t Count() const { return m_defs.size(); }
		const OperationDef& At(size_t index) const { return m_defs[index]; }
		OperationDef& MutableAt(size_t index) { return m_defs[index]; }
		/// Indice de l'opération \p id, ou kNone.
		size_t IndexOf(std::string_view id) const;
		/// Retire l'opération d'indice \p index (point de quête introuvable au chargement).
		void Remove(size_t index) { m_defs.erase(m_defs.begin() + static_cast<std::ptrdiff_t>(index)); }

	private:
		std::vector<OperationDef> m_defs;
	};

	/// Moment de la vie d'une opération.
	enum class OperationPhase : uint8_t
	{
		Idle = 0,     ///< attend ses premiers participants
		Running = 1,  ///< en cours
		Cooldown = 2, ///< terminée, au repos
	};

	/// Où est l'objet unique.
	enum class OperationObjectState : uint8_t
	{
		Absent = 0,    ///< pas d'opération en cours
		AtRest = 1,    ///< à son point de repos
		Carried = 2,   ///< dans les mains d'un participant
		Dropped = 3,   ///< à terre, là où il a été lâché
		Delivered = 4, ///< livré : l'opération est close
	};

	/// Issue d'une mission pendant une tenue.
	enum class OperationMissionOutcome : uint8_t
	{
		Open = 0,
		Succeeded = 1,
		Failed = 2,
	};

	/// Ce que le shard doit appliquer (dans l'ordre d'émission).
	struct OperationEvent
	{
		enum class Kind : uint8_t
		{
			Started,          ///< l'opération commence
			ObjectPlaced,     ///< objet visible à (x, y, z) : au repos ou à terre
			ObjectTaken,      ///< pris par \ref characterId : l'objet posé disparaît
			ObjectDropped,    ///< lâché par \ref characterId (\ref reason) ; ObjectPlaced suit
			ObjectReturned,   ///< resté à terre trop longtemps : retiré, ObjectPlaced (repos) suit
			MissionSucceeded, ///< mission \ref mission réussie
			MissionFailed,    ///< mission \ref mission manquée
			Ended,            ///< opération close (\ref reason) : retirer l'objet posé
			Reopened,         ///< repos écoulé : l'opération peut se tenir de nouveau
		};
		Kind kind = Kind::Started;
		size_t mission = static_cast<size_t>(-1);
		uint64_t characterId = 0;
		double x = 0.0, y = 0.0, z = 0.0;
		/// ObjectDropped : "limit" (port trop long), "left" (sorti de l'aire, déconnecté, tombé,
		/// posé), "done" (sa mission est finie). Ended : "delivered", "timeout", "complete".
		std::string reason;
	};

	/// Résultat d'une tentative de prise de l'objet.
	enum class OperationTakeResult : uint8_t
	{
		Taken = 0,
		NotRunning = 1,     ///< pas d'opération en cours
		NotEnrolled = 2,    ///< le personnage n'a pas de mission dans cette opération
		MissionDone = 3,    ///< sa mission est déjà réussie ou manquée
		AlreadyCarried = 4, ///< quelqu'un le porte
		Locked = 5,         ///< il l'a lâché il y a moins de repick_seconds
		NotThere = 6,       ///< objet absent ou déjà livré
	};

	/// Une opération vivante : phase, participants, objet unique, issues des missions.
	class OperationRun final
	{
	public:
		/// \param def définition (doit survivre à l'objet). \param restX,restY,restZ point de repos de l'objet.
		OperationRun(const OperationDef* def, double restX, double restY, double restZ);

		const OperationDef& Def() const { return *m_def; }
		OperationPhase Phase() const { return m_phase; }
		OperationObjectState ObjectState() const { return m_object; }
		uint64_t Carrier() const { return m_carrier; }
		/// Position de l'objet posé (repos ou à terre) ; celle du porteur s'il est porté.
		void ObjectPosition(double& outX, double& outY, double& outZ) const { outX = m_objX; outY = m_objY; outZ = m_objZ; }
		OperationMissionOutcome Outcome(size_t mission) const;
		/// Secondes cumulées par une mission Hold (0 pour les autres buts).
		uint32_t HoldSeconds(size_t mission) const;
		/// Secondes restantes avant la fin (Running), sinon 0.
		uint32_t SecondsLeft(uint64_t nowMs) const;
		/// Secondes de repos restantes (Cooldown), sinon 0.
		uint32_t CooldownLeft(uint64_t nowMs) const;
		/// Mission du personnage dans la tenue en cours, ou OperationCatalog::kNone.
		size_t MissionOf(uint64_t characterId) const;
		const std::unordered_map<uint64_t, size_t>& Participants() const { return m_participants; }

		/// Idle -> Running : pose l'objet à son point de repos. \return false hors Idle.
		bool Start(uint64_t nowMs, std::vector<OperationEvent>& events);
		/// Inscrit \p characterId à la mission \p mission (une seule mission par personnage et
		/// par tenue : la première garde). \return false hors Running ou mission inconnue.
		bool Enroll(uint64_t characterId, size_t mission);
		/// Le personnage tente de prendre l'objet (le shard a vérifié qu'il est à portée).
		OperationTakeResult Take(uint64_t characterId, uint64_t nowMs, std::vector<OperationEvent>& events);
		/// Le porteur lâche l'objet à (x, y, z). Sans effet si \p characterId ne le porte pas.
		void Release(uint64_t characterId, double x, double y, double z, std::string_view reason, uint64_t nowMs,
			std::vector<OperationEvent>& events);
		/// Position du porteur (à chaque tick du shard) : livre l'objet s'il entre dans la zone
		/// de livraison de SA mission. Sans effet si l'objet n'est pas porté.
		void CarrierAt(double x, double y, double z, uint64_t nowMs, std::vector<OperationEvent>& events);
		/// Fait avancer le temps : cumul des missions Hold, port trop long, retour de l'objet
		/// à terre, fin de la durée, fin du repos.
		void Tick(uint64_t nowMs, std::vector<OperationEvent>& events);

	private:
		void Decide(size_t mission, bool success, std::vector<OperationEvent>& events);
		void End(std::string_view reason, uint64_t nowMs, std::vector<OperationEvent>& events);
		void Place(OperationObjectState state, double x, double y, double z, uint64_t nowMs, std::vector<OperationEvent>& events);
		bool AllDecided() const;

		const OperationDef* m_def;
		double m_restX, m_restY, m_restZ;
		OperationPhase m_phase = OperationPhase::Idle;
		OperationObjectState m_object = OperationObjectState::Absent;
		uint64_t m_startedMs = 0;
		uint64_t m_endedMs = 0;
		uint64_t m_lastTickMs = 0;
		uint64_t m_carrier = 0;
		uint64_t m_takenMs = 0;    ///< début du port en cours
		uint64_t m_droppedMs = 0;  ///< instant de la chute (Dropped)
		double m_objX = 0.0, m_objY = 0.0, m_objZ = 0.0;
		std::unordered_map<uint64_t, size_t> m_participants;   ///< personnage -> mission
		std::unordered_map<uint64_t, uint64_t> m_lockedUntil;  ///< personnage -> reprise possible à (ms)
		std::vector<OperationMissionOutcome> m_outcomes;
		std::vector<uint64_t> m_holdMs;                        ///< cumul par mission (ms)
	};
}
