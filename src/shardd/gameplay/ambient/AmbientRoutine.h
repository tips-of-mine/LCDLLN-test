#pragma once

// Monde vivant (chantier « Royaumes ») — routines des PNJ d'ambiance.
//
// Un PNJ d'ambiance (villageois, garde, marchand, voyageur…) est un mob du
// shard dont l'archétype est de comportement « ambient » (non attaquable, sans
// aggro) et dont le spawner porte une ROUTINE :
//   - tour   : boucle sur un chemin (porte → rues → porte), pauses aléatoires ;
//   - patrol : boucle (ou aller-retour si pingPong) sur un chemin, rondes ;
//   - post   : reste à son poste (petite errance), regarde un point ;
//   - wander : errance libre dans un rayon autour de son point d'attache.
// Un horaire (day / night / always) décide s'il est dehors ; hors de son
// horaire, il rentre à son point de départ (sa porte) puis disparaît.
//
// Module PUR (ni réseau, ni ServerApp) : logique de décision testable
// (ambient_routine_tests). ServerApp applique les déplacements.

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace engine::server::ambient
{
	enum class RoutineKind : uint8_t { None = 0, Tour, Patrol, Post, Wander };
	enum class RoutineSchedule : uint8_t { Always = 0, Day, Night };

	/// Point d'une routine (m, global). \p y : altitude RÉELLE (v1.0.143, routines à
	/// altitude réelle de la ville-tour : paliers et volées) ; ignorée sinon.
	struct RoutinePoint { float x = 0.0f; float z = 0.0f; float y = 0.0f; };

	/// Définition (données de spawner, immuables).
	struct RoutineDefinition
	{
		RoutineKind kind = RoutineKind::None;
		RoutineSchedule schedule = RoutineSchedule::Always;
		std::vector<RoutinePoint> path;
		float pauseMinSec = 2.0f;
		float pauseMaxSec = 8.0f;
		float pauseChance = 0.35f;   ///< probabilité de marquer une pause à un point
		float wanderRadiusMeters = 0.0f;
		bool pingPong = false;
		bool hasFacePoint = false;   ///< post : point regardé à l'arrêt
		RoutinePoint facePoint;
		/// v1.0.143 — routine à ALTITUDE RÉELLE (spawners.json : `realHeight` + `pathY`) :
		/// chaque point du chemin porte son altitude (RoutinePoint::y) ; le PNJ suit cette
		/// altitude (interpolée le long du segment) au lieu de garder celle du spawner, et
		/// rentre chez lui en refaisant son chemin à l'envers (jamais en ligne droite).
		bool realHeight = false;
	};

	/// État courant d'un PNJ (mutable, par mob).
	struct RoutineState
	{
		uint32_t waypoint = 0;       ///< index de la cible courante dans `path`
		int8_t direction = 1;        ///< +1 / -1 (aller-retour)
		bool hasTarget = false;
		RoutinePoint target;
		uint32_t pauseUntilTick = 0; ///< tick serveur de fin de pause (0 = pas de pause)
		bool goingHome = false;      ///< hors horaire : rentre à son point de départ
		/// v1.0.143 — point d'où part le segment en cours (cible précédente), pour
		/// l'interpolation de l'altitude réelle.
		RoutinePoint origin;
		/// v1.0.143 — retour au logis le long du chemin, à l'envers (routine à altitude réelle).
		bool homeRetrace = false;
		/// Playtest 17/12/2026 — joueur devant lequel le PNJ s'est arrêté (0 = aucun) et tick
		/// du début de l'arrêt : la pause « curiosité » est bornée (cf. ShouldPauseForPlayer).
		uint64_t pausePlayerEntityId = 0;
		uint32_t pausePlayerStartTick = 0;
		/// Playtest du 17/12/2026 (soir, « 5 PNJ bloqués ensemble qui marchent en continu ») :
		/// meilleure distance à la cible atteinte (m, < 0 = aucune mesure) et tick où elle l'a été
		/// (cf. IsStuckOnTheWay).
		float progressBestDistance = -1.0f;
		uint32_t progressSinceTick = 0;
	};

	/// Convertit les libellés JSON. Inconnu → None / Always (et false).
	bool ParseRoutineKind(std::string_view text, RoutineKind& out);
	bool ParseRoutineSchedule(std::string_view text, RoutineSchedule& out);

	/// Vrai si le PNJ doit être dehors à l'heure de jeu \p hours ∈ [0,24).
	/// Day : 6 h → 21 h ; Night : 20 h → 6 h (relève au crépuscule).
	bool IsScheduleOpen(RoutineSchedule schedule, float hours);

	/// Point de départ / de retour (porte) : premier point du chemin, sinon le
	/// point d'attache du spawner.
	RoutinePoint HomePoint(const RoutineDefinition& def, float homeX, float homeZ);

	/// Choisit la PROCHAINE cible après une arrivée (ou au démarrage si
	/// `state.hasTarget` est faux). \p roll01 renvoie un réel uniforme [0,1).
	/// Effet de bord : met à jour `state` (waypoint, direction, target).
	void ChooseNextTarget(const RoutineDefinition& def, RoutineState& state,
		float homeX, float homeZ, float (*roll01)(void* ctx), void* ctx);

	/// Durée de pause (s) à tirer à l'arrivée sur une cible, ou 0 si pas de pause.
	float RollPauseSeconds(const RoutineDefinition& def, float (*roll01)(void* ctx), void* ctx);

	/// v1.0.143 — altitude réelle en (\p x, \p z) sur le segment \p from → \p to :
	/// interpolation linéaire selon la projection du point sur le segment (bornée aux
	/// extrémités). Segment dégénéré : altitude de \p to.
	float RoutineHeightAlong(const RoutinePoint& from, const RoutinePoint& to, float x, float z);

	/// v1.0.143 — début du retour au logis d'une routine à altitude réelle : le PNJ revient
	/// sur ses pas (cible : point précédent du chemin, origine : la cible en cours). Sans
	/// chemin : cible = logis. Effet de bord : `state` (homeRetrace, waypoint, target, origin).
	void BeginHomeRetrace(const RoutineDefinition& def, RoutineState& state, float homeX, float homeZ);

	/// v1.0.143 — arrivée sur une cible du retour au logis : \return true si le logis
	/// (premier point du chemin) est atteint ; sinon passe au point précédent.
	/// Effet de bord : `state` (waypoint, target, origin).
	bool AdvanceHomeRetrace(const RoutineDefinition& def, RoutineState& state);

	/// Playtest 17/12/2026 (« un joueur immobile finit entouré de PNJ ») — pause « curiosité »
	/// d'un PNJ d'ambiance près d'un joueur, BORNÉE : le PNJ s'arrête et regarde le joueur au
	/// plus \p maxPauseTicks, puis reprend sa route et ignore ce joueur tant qu'il reste près
	/// de lui ; un autre joueur, ou le même revenu après s'être éloigné, relance une pause.
	/// \param nearestPlayerEntityId joueur le plus proche dans le rayon de pause, 0 = aucun.
	/// \param nowTick tick serveur courant.
	/// \return true si le PNJ doit rester arrêté ce pas-ci. Effet de bord : met à jour
	///         state.pausePlayerEntityId / pausePlayerStartTick.
	bool ShouldPauseForPlayer(RoutineState& state, uint64_t nearestPlayerEntityId, uint32_t nowTick, uint32_t maxPauseTicks);

	/// Playtest du 17/12/2026 (soir) — PNJ qui « marche sur place » : bloqué par d'autres PNJ
	/// (séparation entre mobs) ou par le décor, il ne se rapproche plus de sa cible.
	/// \param distanceToTarget distance actuelle à la cible (m).
	/// \param nowTick tick serveur courant.
	/// \param windowTicks durée sans progrès (gain < 0,5 m) au-delà de laquelle il est bloqué.
	/// \return true si le PNJ n'a pas gagné 0,5 m depuis \p windowTicks : l'appelant le traite
	///         comme arrivé (pause, cible suivante) puis appelle ResetProgressWatch.
	/// Effet de bord : met à jour state.progressBestDistance / progressSinceTick.
	bool IsStuckOnTheWay(RoutineState& state, float distanceToTarget, uint32_t nowTick, uint32_t windowTicks);

	/// Oublie la mesure de progrès (nouvelle cible, arrivée, pause).
	inline void ResetProgressWatch(RoutineState& state)
	{
		state.progressBestDistance = -1.0f;
		state.progressSinceTick = 0;
	}
}
