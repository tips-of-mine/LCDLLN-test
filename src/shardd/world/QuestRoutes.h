#pragma once

// Trajets d'escorte et gardes d'infiltration (lot 3 bis du 09/12/2026, docs/world/QUETES.md §13).
//
// Une ESCORTE (`escort`) est un PNJ — et, s'il y en a un, son chariot — qui suit un trajet à
// points de passage ; l'objectif « escorter » la vise par `escort:<id>`. Des EMBUSCADES
// (`ambushes`) font apparaître des créatures quand le PNJ atteint un point du trajet : elles
// s'en prennent au PNJ, qui peut mourir (décision du propriétaire : Q1 a).
//
// Un GARDE (`guard`) appartient à une zone gardée (`zone`) : il fait sa ronde entre ses points
// (un seul point : garde posté, tourné vers `yaw_deg`) et voit dans un cône devant lui
// (décision Q4 a). L'objectif « s'infiltrer » nomme la zone par `alertZone`.
//
// Fichier `world/<monde>/quest_routes.json`, généré par la boîte à outils (PlaceEscortRoute,
// PlaceGuard), lu par le shard seul :
//   { "schema_version": 1, "world": "royaumes", "escort_count": 1, "guard_count": 2,
//     "escorts": [ { "id": "oracle_pelerin", "name": "Pèlerin", "archetype": 178,
//                    "wagon_archetype": 179, "speed_mps": 1.8, "point_count": 3,
//                    "points": [ { "x": 0, "y": 300, "z": 0 }, … ],
//                    "ambush_count": 1,
//                    "ambushes": [ { "at_point": 1, "archetype": 162, "count": 3 } ] } ],
//     "guards":  [ { "id": "enclos_garde_1", "zone": "enclos", "archetype": 180,
//                    "vision_deg": 120, "range_m": 14, "yaw_deg": 90, "speed_mps": 1.4,
//                    "point_count": 2, "points": [ … ] } ] }
//
// Module pur : aucun accès réseau, testé par quest_routes_tests.

#include "src/shared/core/Config.h"
#include "src/shared/world/WorldCells.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace engine::server
{
	/// Un point de passage. Coordonnées GLOBALES de la carte (mètres).
	struct QuestRoutePoint
	{
		double x = 0.0;
		double y = 0.0;
		double z = 0.0;
	};

	/// Créatures qui surgissent quand le PNJ escorté atteint le point \ref atPoint.
	struct QuestAmbushDef
	{
		uint32_t atPoint = 0;       ///< indice du point de passage déclencheur
		uint32_t archetypeId = 0;
		uint32_t count = 1;         ///< nombre de créatures (1 à kMaxAmbushCount)
	};

	/// Une escorte : PNJ (et chariot facultatif) sur un trajet.
	struct QuestEscortDef
	{
		std::string id;
		std::string name;
		engine::world::cells::CellMap map = engine::world::cells::CellMap::Royaumes;
		uint32_t archetypeId = 0;        ///< PNJ escorté (conducteur à pied s'il y a un chariot)
		uint32_t wagonArchetypeId = 0;   ///< chariot qui suit le PNJ ; 0 = aucun
		float speedMetersPerSecond = 1.8f;
		std::vector<QuestRoutePoint> points;   ///< au moins 2
		std::vector<QuestAmbushDef> ambushes;
	};

	/// Un garde d'une zone d'infiltration.
	struct QuestGuardDef
	{
		std::string id;
		std::string zone;                ///< zone gardée (`alertZone` des étapes Infiltrate)
		engine::world::cells::CellMap map = engine::world::cells::CellMap::Royaumes;
		uint32_t archetypeId = 0;
		float visionDegrees = 120.0f;    ///< ouverture totale du cône de vision
		float rangeMeters = 14.0f;       ///< portée de vue, joueur debout
		float yawDegrees = 0.0f;         ///< garde posté : direction du regard (0 = +Z, 90 = +X)
		float speedMetersPerSecond = 1.4f;
		std::vector<QuestRoutePoint> points;   ///< 1 = posté ; 2 et plus = ronde en aller-retour
	};

	/// Table des escortes et des gardes de toutes les cartes (immuable après chargement).
	class QuestRoutes final
	{
	public:
		static constexpr int64_t kMaxPerFile = 1024;     ///< escortes ou gardes par fichier
		static constexpr int64_t kMaxPoints = 64;        ///< points par trajet
		static constexpr int64_t kMaxAmbushes = 16;      ///< embuscades par escorte
		static constexpr uint32_t kMaxAmbushCount = 12;  ///< créatures par embuscade
		static constexpr size_t kNone = static_cast<size_t>(-1);

		/// Ajoute les entrées d'une carte depuis un texte quest_routes.json (carte = champ
		/// "world"). Une entrée sans identifiant, sans archétype, à coordonnées invalides ou
		/// au trajet trop court (escorte : 2 points ; garde : 1) est ignorée ; un identifiant
		/// déjà connu de la carte est remplacé.
		/// \return false (rien ajouté) si JSON invalide, schema_version ≠ 1 ou monde inconnu.
		bool AddFromText(std::string_view json, std::string& outError);

		/// Charge `world/<monde>/quest_routes.json` de chaque carte depuis `paths.content`
		/// (remplace le contenu). Un fichier absent n'est pas une erreur (cité dans
		/// \p outWarning). \return false si un fichier présent est invalide (table vide).
		bool LoadForCellWorld(const engine::core::Config& config, std::string& outError, std::string& outWarning);

		void Clear() { m_escorts.clear(); m_guards.clear(); }
		const std::vector<QuestEscortDef>& Escorts() const { return m_escorts; }
		const std::vector<QuestGuardDef>& Guards() const { return m_guards; }

		/// Indice de l'escorte \p id (toutes cartes), ou kNone.
		size_t EscortIndexOf(std::string_view id) const;
		/// Vrai si un garde au moins appartient à la zone \p zone.
		bool HasZone(std::string_view zone) const;

	private:
		std::vector<QuestEscortDef> m_escorts;
		std::vector<QuestGuardDef> m_guards;
	};
}
