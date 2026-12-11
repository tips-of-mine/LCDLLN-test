// world_blockers_tests — murs invisibles vérifiés par le shard (boîte à outils, 10/12/2026) :
// lecture de blockers.json, traversée, hauteur, départ dans le mur. Module pur.
// Pattern repo : int main() + vérifications + code retour.

#include "src/shardd/world/WorldBlockers.h"

#include <cmath>
#include <cstdio>
#include <string>

namespace
{
	int g_fail = 0;
	void Check(bool ok, const char* what)
	{
		if (!ok) { std::printf("FAIL: %s\n", what); ++g_fail; }
	}

	/// Un mur le long de X (10 m × 0,3 m, de y = 100 à 103), un mur en biais, un garde-corps
	/// bas (ignoré : client seul), puis trois entrées invalides.
	const char* kInterieurs = R"({ "schema_version": 1, "world": "interieurs", "blocker_count": 6, "blockers": [
	  { "id": "mur_x", "x": 0, "z": 0, "axis_x": 2, "axis_z": 0, "half_along": 5, "half_thick": 0.15, "y": 100, "height": 3 },
	  { "id": "mur_biais", "x": 100, "z": 100, "axis_x": 1, "axis_z": 1, "half_along": 4, "half_thick": 0.2, "y": 0, "height": 4 },
	  { "id": "garde_corps", "x": 0, "z": 50, "axis_x": 1, "axis_z": 0, "half_along": 5, "half_thick": 0.15, "y": 100, "height": 1.1 },
	  { "id": "axe_nul", "x": 0, "z": 80, "axis_x": 0, "axis_z": 0, "half_along": 5, "half_thick": 0.15, "y": 0, "height": 3 },
	  { "id": "taille_nulle", "x": 0, "z": 90, "axis_x": 1, "axis_z": 0, "half_along": 0, "half_thick": 0.15, "y": 0, "height": 3 },
	  { "id": "sans_z", "x": 0, "axis_x": 1, "axis_z": 0, "half_along": 5, "half_thick": 0.15, "y": 0, "height": 3 } ] })";
}

int main()
{
	using engine::server::WorldBlockers;
	using engine::world::cells::CellMap;

	WorldBlockers walls;
	std::string err;
	Check(!walls.AddFromText("{", err) && walls.Count() == 0, "JSON invalide refuse");
	Check(!walls.AddFromText(R"({ "schema_version": 2, "world": "interieurs" })", err), "schema_version 2 refuse");
	Check(!walls.AddFromText(R"({ "schema_version": 1, "world": "nulle_part" })", err), "monde inconnu refuse");
	Check(walls.AddFromText(kInterieurs, err) && walls.Count() == 2, "deux murs gardes (garde-corps bas et entrees invalides ignores)");
	if (walls.Count() != 2)
		return 1;
	Check(walls.At(0).id == "mur_x" && walls.At(0).axisX == 1.0 && walls.At(0).axisZ == 0.0, "axe normalise");

	const CellMap in = CellMap::Interieurs;
	// Traversée franche du mur le long de X (de z = -1 à z = +1).
	Check(walls.FirstCrossed(in, 0.0, -1.0, 0.0, 1.0, 100.0) == 0, "traversee refusee");
	Check(walls.FirstCrossed(in, 0.0, 1.0, 0.0, -1.0, 100.0) == 0, "traversee refusee dans l'autre sens");
	// Entrée dans le mur sans en ressortir.
	Check(walls.FirstCrossed(in, 0.0, -1.0, 0.0, 0.0, 100.0) == 0, "entree dans le mur refusee");
	// Longer le mur, s'en éloigner, passer au bout.
	Check(walls.FirstCrossed(in, -4.0, -1.0, 4.0, -1.0, 100.0) == WorldBlockers::kNone, "longer le mur est permis");
	Check(walls.FirstCrossed(in, 0.0, -1.0, 0.0, -3.0, 100.0) == WorldBlockers::kNone, "s'eloigner est permis");
	Check(walls.FirstCrossed(in, 6.0, -1.0, 6.0, 1.0, 100.0) == WorldBlockers::kNone, "passer au bout du mur est permis");
	// Hauteur : au-dessus du mur, ou bien en dessous.
	Check(walls.FirstCrossed(in, 0.0, -1.0, 0.0, 1.0, 103.0) == WorldBlockers::kNone, "au-dessus du mur : permis");
	Check(walls.FirstCrossed(in, 0.0, -1.0, 0.0, 1.0, 98.5) == 0, "tete dans le mur : refuse");
	Check(walls.FirstCrossed(in, 0.0, -1.0, 0.0, 1.0, 97.9) == WorldBlockers::kNone, "sous le mur : permis");
	// Départ dans le mur : on laisse sortir.
	Check(walls.FirstCrossed(in, 0.0, 0.05, 0.0, 2.0, 100.0) == WorldBlockers::kNone, "sortir d'un mur est permis");
	// Mur en biais (axe à 45°) : traversée perpendiculaire, puis déplacement parallèle.
	Check(walls.FirstCrossed(in, 99.0, 101.0, 101.0, 99.0, 1.0) == 1, "mur en biais : traversee refusee");
	Check(walls.FirstCrossed(in, 98.0, 100.0, 100.0, 102.0, 1.0) == WorldBlockers::kNone, "mur en biais : le longer est permis");
	// Garde-corps bas : non vérifié par le shard.
	Check(walls.FirstCrossed(in, 0.0, 49.0, 0.0, 51.0, 100.0) == WorldBlockers::kNone, "garde-corps bas : client seul");
	// Autre carte, déplacement nul, coordonnées non finies.
	Check(walls.FirstCrossed(CellMap::Royaumes, 0.0, -1.0, 0.0, 1.0, 100.0) == WorldBlockers::kNone, "autre carte : rien");
	Check(walls.FirstCrossed(in, 0.0, -1.0, 0.0, -1.0, 100.0) == WorldBlockers::kNone, "deplacement nul : rien");
	Check(walls.FirstCrossed(in, 0.0, -1.0, 0.0, std::nan(""), 100.0) == WorldBlockers::kNone, "coordonnee non finie : rien");

	if (g_fail == 0) std::printf("world_blockers_tests : OK\n");
	return g_fail == 0 ? 0 : 1;
}
