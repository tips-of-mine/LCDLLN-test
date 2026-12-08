#pragma once

// Moteur de rencontre (atelier du propriétaire du 07/12/2026, lot « salle des Échos ») :
// boss à PHASES et groupes LIÉS, pilotés par données.
//
// Les créatures du shard n'ont que des statistiques (CreatureArchetypeLibrary). Ce module
// ajoute, pour les mobs d'une carte instanciée, deux comportements décrits dans
// `encounters/encounters.json` (lu par le shard seul) :
//
//   1. Rencontre de BOSS (`boss_archetype`) : une suite de phases, chacune déclenchée quand
//      la vie du boss passe sous `at_health_pct` (100 = dès le début). Une phase peut :
//        - annoncer un message aux joueurs de l'exemplaire (`notice`) ;
//        - invoquer des renforts (`summon` : archétype, nombre, rayon) ;
//        - rendre le boss invulnérable tant que ces renforts vivent (`shield_until_summons_dead`) ;
//        - envoyer d'autres renforts à intervalle régulier tant que ceux de la phase vivent
//          (`reinforce` : archétype, nombre, période, plafond de vivants) ;
//        - lancer une incantation (`cast` : durée). Elle est INTERROMPUE si les renforts de
//          la phase meurent tous avant la fin ; sinon elle aboutit et signale `fail_event`
//          à la carte instanciée (condition d'échec `boss_event` du modèle).
//      Les phases s'enchaînent une à une : la suivante attend la fin de celle en cours.
//
//   2. Groupe LIÉ (`linked_archetype`) : les mobs de cet archétype d'un exemplaire tombent
//      ensemble ou pas du tout. À la première mort, une fenêtre de `window_seconds` s'ouvre ;
//      s'il reste un survivant à son terme, les morts se relèvent.
//
// Événements signalés à la carte instanciée (objectifs comptés, InstanceDirectory) :
// `encounter:<id>:<phase>` à chaque début de phase, `encounter:<id>:done` à la fin.
//
// Le module ne touche à aucun mob : il reçoit des mesures (vie, renforts vivants, heure) et
// rend des ORDRES que ServerApp applique (src/shardd/app/ServerAppMechanisms.cpp, TickEncounters). Module PUR
// (Config seul) : testé seul (encounter_runtime_tests). Pas thread-safe : thread de tick.

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace engine::core { class Config; }

namespace engine::server
{
	/// Renforts invoqués par une phase.
	struct EncounterSummon
	{
		uint32_t archetypeId = 0;  ///< archétype des renforts (0 = aucun)
		uint32_t count = 0;        ///< nombre (1..16)
		float radiusMeters = 8.0f; ///< cercle autour du boss où ils apparaissent (m)
	};

	/// Renforts périodiques d'une phase (tant que ses renforts de départ vivent).
	struct EncounterReinforce
	{
		uint32_t archetypeId = 0;   ///< archétype (0 = aucun renfort périodique)
		uint32_t count = 1;         ///< par vague (1..8)
		uint32_t everySeconds = 20; ///< période (5..600 s)
		uint32_t maxAlive = 4;      ///< pas de vague tant qu'il en reste autant en vie
		float radiusMeters = 8.0f;  ///< cercle autour du boss (m)
	};

	/// Incantation d'une phase.
	struct EncounterCast
	{
		uint32_t seconds = 0;         ///< durée (0 = pas d'incantation ; 3..600 s)
		std::string failEvent;        ///< événement signalé si elle aboutit (vide = sans effet)
		std::string completedNotice;  ///< message si elle aboutit
		std::string interruptedNotice;///< message si elle est interrompue
	};

	/// Une phase d'une rencontre de boss.
	struct EncounterPhase
	{
		std::string id;                 ///< identifiant court (ex. "chant"), unique dans la rencontre
		uint32_t atHealthPct = 100;     ///< déclenchée quand la vie du boss ≤ ce pourcentage (1..100)
		std::string notice;             ///< message aux joueurs de l'exemplaire au début de la phase
		EncounterSummon summon;
		bool shieldUntilSummonsDead = false;
		EncounterReinforce reinforce;
		EncounterCast cast;
	};

	/// Une rencontre (une entrée de encounters.json).
	struct EncounterDef
	{
		std::string id;                  ///< identifiant stable (ex. "gardien_echos")
		uint32_t bossArchetypeId = 0;    ///< rencontre de boss : archétype du boss
		std::vector<EncounterPhase> phases; ///< triées par at_health_pct décroissant
		uint32_t linkedArchetypeId = 0;  ///< groupe lié : archétype des membres
		uint32_t windowSeconds = 8;      ///< groupe lié : fenêtre pour tous les abattre (3..120 s)
		std::string reviveNotice;        ///< groupe lié : message quand les morts se relèvent
		std::string doneNotice;          ///< message à la fin de la rencontre (boss mort, groupe abattu)
	};

	/// Table des rencontres (immuable après chargement).
	class EncounterLibrary final
	{
	public:
		/// Ajoute les rencontres d'un texte encounters.json. Une rencontre sans identifiant, ou
		/// sans boss ni groupe lié, est ignorée (citée dans \p outWarning).
		/// \return false (rien ajouté) si JSON invalide ou schema_version ≠ 1.
		bool AddFromText(std::string_view json, std::string& outError, std::string& outWarning);

		/// Charge `encounters/encounters.json` depuis `paths.content` (remplace le contenu).
		/// Fichier absent : table vide, sans erreur (cité dans \p outWarning).
		bool LoadFromContent(const engine::core::Config& config, std::string& outError, std::string& outWarning);

		void Clear() { m_defs.clear(); }
		size_t Count() const { return m_defs.size(); }
		const std::vector<EncounterDef>& All() const { return m_defs; }

		/// Rencontre de boss de l'archétype \p archetypeId, ou nullptr.
		const EncounterDef* FindByBoss(uint32_t archetypeId) const;
		/// Groupe lié de l'archétype \p archetypeId, ou nullptr.
		const EncounterDef* FindByLinked(uint32_t archetypeId) const;

	private:
		std::vector<EncounterDef> m_defs;
	};

	/// Ordre d'invocation rendu par \ref BossEncounterState::Update.
	struct EncounterSummonOrder
	{
		uint32_t archetypeId = 0;
		uint32_t count = 0;
		float radiusMeters = 8.0f;
		bool countsForPhase = false; ///< vrai : renforts de la phase (bouclier, interruption) ; faux : vague périodique
	};

	/// Mesures d'un boss à un instant (fournies par ServerApp).
	struct BossEncounterInput
	{
		uint64_t nowMs = 0;        ///< horloge monotone (ms)
		bool bossAlive = true;
		uint32_t health = 0;       ///< vie actuelle du boss
		uint32_t maxHealth = 1;    ///< vie maximale (> 0)
		uint32_t phaseSummonsAlive = 0; ///< renforts de la phase en cours encore en vie
		uint32_t reinforcementsAlive = 0; ///< renforts périodiques encore en vie
	};

	/// Ordres à appliquer après un Update.
	struct BossEncounterActions
	{
		std::vector<EncounterSummonOrder> summons;
		bool shieldChanged = false; ///< vrai : appliquer \ref shielded au boss
		bool shielded = false;      ///< boss invulnérable
		std::vector<std::string> notices; ///< messages aux joueurs de l'exemplaire
		std::vector<std::string> events;  ///< événements à signaler à la carte instanciée
	};

	/// État d'UNE rencontre de boss dans un exemplaire.
	class BossEncounterState final
	{
	public:
		/// Fait avancer la rencontre. À appeler à chaque tick d'instance, renforts invoqués
		/// par l'Update précédent déjà posés (leur nombre est lu au tick suivant).
		BossEncounterActions Update(const EncounterDef& def, const BossEncounterInput& input);

		bool Done() const { return m_done; }
		bool Shielded() const { return m_shielded; }
		/// Vrai tant qu'une incantation est en cours ; \p outRemainingMs = temps restant.
		bool Casting(uint64_t nowMs, uint64_t& outRemainingMs) const;
		/// Indice de la phase en cours (kNoPhase = aucune).
		size_t ActivePhase() const { return m_active; }
		static constexpr size_t kNoPhase = static_cast<size_t>(-1);

	private:
		void EndPhase(BossEncounterActions& actions);

		size_t m_next = 0;            ///< prochaine phase à déclencher
		size_t m_active = kNoPhase;   ///< phase en cours
		bool m_awaitSpawn = false;    ///< phase tout juste lancée : ses renforts ne sont pas encore comptés
		bool m_shielded = false;
		bool m_casting = false;
		uint64_t m_castEndMs = 0;
		uint64_t m_nextReinforceMs = 0;
		bool m_done = false;
	};

	/// Décision d'un groupe lié après un Update.
	enum class LinkedGroupAction : uint8_t
	{
		None = 0,   ///< rien à faire
		Revive = 1, ///< fenêtre écoulée avec des survivants : relever les morts
		Done = 2,   ///< tous abattus dans la fenêtre : rencontre terminée (rendu une seule fois)
	};

	/// État d'UN groupe lié dans un exemplaire.
	class LinkedGroupState final
	{
	public:
		/// \param alive membres en vie, \param total membres du groupe (> 0), \param nowMs horloge (ms).
		LinkedGroupAction Update(const EncounterDef& def, uint32_t alive, uint32_t total, uint64_t nowMs);
		bool Done() const { return m_done; }

	private:
		uint64_t m_windowStartMs = 0; ///< 0 = aucune mort en attente
		bool m_done = false;
	};
}
