// quest_routes_tests — trajets d'escorte et gardes d'infiltration (lot 3 bis du 09/12/2026).
// Module pur. Pattern repo : int main() + vérifications + code retour.

#include "src/shardd/world/QuestRoutes.h"

#include <cstdio>
#include <string>

using engine::server::QuestRoutes;
namespace cells = engine::world::cells;

namespace
{
	int g_fail = 0;
	void Check(bool ok, const char* what)
	{
		if (!ok) { std::printf("FAIL: %s\n", what); ++g_fail; }
	}
}

int main()
{
	const char* royaumes = R"({ "schema_version": 1, "world": "royaumes", "escort_count": 4, "guard_count": 4,
	  "escorts": [
	    { "id": "pelerin", "name": "Pelerin", "archetype": 178, "wagon_archetype": 179, "speed_mps": 1.8, "point_count": 3,
	      "points": [ { "x": 0, "y": 300, "z": 0 }, { "x": 50, "y": 300, "z": 0 }, { "x": 50, "y": 301, "z": 60 } ],
	      "ambush_count": 3, "ambushes": [ { "at_point": 1, "archetype": 162, "count": 3 },
	                                       { "at_point": 0, "archetype": 162, "count": 2 },
	                                       { "at_point": 9, "archetype": 162, "count": 2 } ] },
	    { "id": "court", "archetype": 178, "point_count": 1, "points": [ { "x": 0, "y": 0, "z": 0 } ] },
	    { "id": "sans_archetype", "point_count": 2, "points": [ { "x": 0, "y": 0, "z": 0 }, { "x": 1, "y": 0, "z": 1 } ] },
	    { "archetype": 178, "point_count": 2, "points": [ { "x": 0, "y": 0, "z": 0 }, { "x": 1, "y": 0, "z": 1 } ] } ],
	  "guards": [
	    { "id": "garde_poste", "zone": "enclos", "archetype": 180, "vision_deg": 120, "range_m": 14, "yaw_deg": 90,
	      "point_count": 1, "points": [ { "x": 10, "y": 300, "z": 10 } ] },
	    { "id": "garde_ronde", "zone": "enclos", "archetype": 180, "speed_mps": 1.4, "point_count": 2,
	      "points": [ { "x": 0, "y": 300, "z": 20 }, { "x": 20, "y": 300, "z": 20 } ] },
	    { "id": "sans_zone", "archetype": 180, "point_count": 1, "points": [ { "x": 0, "y": 0, "z": 0 } ] },
	    { "id": "sans_point", "zone": "enclos", "archetype": 180, "point_count": 0, "points": [] } ] })";
	QuestRoutes routes;
	std::string err;
	Check(routes.AddFromText(royaumes, err) && routes.Escorts().size() == 1 && routes.Guards().size() == 2,
		"une escorte et deux gardes valides (trajet trop court, sans archetype, sans identifiant, sans zone ignores)");
	if (routes.Escorts().size() == 1)
	{
		const auto& e = routes.Escorts()[0];
		Check(e.id == "pelerin" && e.map == cells::CellMap::Royaumes && e.archetypeId == 178 && e.wagonArchetypeId == 179
			&& e.points.size() == 3 && e.points[2].z == 60.0 && e.points[2].y == 301.0, "escorte : archetypes et trajet lus");
		Check(e.ambushes.size() == 1 && e.ambushes[0].atPoint == 1 && e.ambushes[0].archetypeId == 162 && e.ambushes[0].count == 3,
			"embuscades au depart ou hors trajet ignorees");
	}
	if (routes.Guards().size() == 2)
	{
		const auto& posted = routes.Guards()[0];
		const auto& patrol = routes.Guards()[1];
		Check(posted.id == "garde_poste" && posted.zone == "enclos" && posted.points.size() == 1 && posted.yawDegrees == 90.0f
			&& posted.visionDegrees == 120.0f && posted.rangeMeters == 14.0f, "garde poste : regard et cone lus");
		Check(patrol.points.size() == 2 && patrol.visionDegrees == 120.0f && patrol.rangeMeters == 14.0f,
			"garde en ronde : valeurs par defaut du cone");
	}
	Check(routes.EscortIndexOf("pelerin") == 0 && routes.EscortIndexOf("absent") == QuestRoutes::kNone, "recherche d'une escorte");
	Check(routes.HasZone("enclos") && !routes.HasZone("ailleurs"), "zone gardee connue");

	// Remplacement d'un identifiant déjà connu ; bornes appliquées.
	Check(routes.AddFromText(R"({ "schema_version": 1, "world": "royaumes", "escort_count": 1, "guard_count": 1,
	  "escorts": [ { "id": "pelerin", "archetype": 200, "speed_mps": 99, "point_count": 2,
	      "points": [ { "x": 1, "y": 0, "z": 1 }, { "x": 2, "y": 0, "z": 2 } ],
	      "ambush_count": 1, "ambushes": [ { "at_point": 1, "archetype": 5, "count": 500 } ] } ],
	  "guards": [ { "id": "garde_poste", "zone": "tour", "archetype": 181, "vision_deg": 900, "range_m": 0.1,
	      "point_count": 1, "points": [ { "x": 0, "y": 0, "z": 0 } ] } ] })", err)
		&& routes.Escorts().size() == 1 && routes.Escorts()[0].archetypeId == 200 && routes.Escorts()[0].speedMetersPerSecond == 8.0f
		&& routes.Escorts()[0].ambushes[0].count == QuestRoutes::kMaxAmbushCount
		&& routes.Guards().size() == 2 && routes.Guards()[0].zone == "tour" && routes.Guards()[0].visionDegrees == 360.0f
		&& routes.Guards()[0].rangeMeters == 2.0f, "identifiant connu remplace, valeurs bornees");

	// Une autre carte s'ajoute sans toucher à la première.
	Check(routes.AddFromText(R"({ "schema_version": 1, "world": "interieurs", "escort_count": 0, "guard_count": 1,
	  "guards": [ { "id": "garde_poste", "zone": "crypte", "archetype": 180, "point_count": 1, "points": [ { "x": 0, "y": 0, "z": 0 } ] } ] })", err)
		&& routes.Guards().size() == 3 && routes.Guards()[2].map == cells::CellMap::Interieurs, "meme identifiant sur une autre carte");

	// Fichiers refusés : rien n'est ajouté.
	QuestRoutes bad;
	Check(!bad.AddFromText("{", err) && !bad.AddFromText(R"({ "schema_version": 2, "world": "royaumes" })", err)
		&& !bad.AddFromText(R"({ "schema_version": 1, "world": "atlantide" })", err) && bad.Escorts().empty() && bad.Guards().empty(),
		"JSON invalide, schema inconnu, monde inconnu refuses");

	if (g_fail == 0) std::printf("quest_routes_tests OK\n");
	return g_fail == 0 ? 0 : 1;
}
