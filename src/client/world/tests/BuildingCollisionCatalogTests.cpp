#include "src/client/world/BuildingCollisionCatalog.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

using engine::world::BuildingCollisionCatalog;

namespace { int g_fail = 0; void check(bool c, const char* m){ if(!c){ std::printf("FAIL: %s\n", m); ++g_fail; } } }

int main()
{
	const char* json = R"({
		"pieces": {
			"door_1_flat": { "passable": true },
			"wall_plaster_straight": {
				"box_count": 1,
				"box_0": { "cx": 0.0, "cy": 1.5, "cz": 0.0, "hx": 1.0, "hy": 1.5, "hz": 0.1 }
			},
			"wall_plaster_door_flat": {
				"box_count": 2,
				"box_0": { "cx": -0.8, "cy": 1.5, "cz": 0.0, "hx": 0.2, "hy": 1.5, "hz": 0.1 },
				"box_1": { "cx":  0.8, "cy": 1.5, "cz": 0.0, "hx": 0.2, "hy": 1.5, "hz": 0.1 }
			}
		}
	})";

	BuildingCollisionCatalog cat;
	check(cat.LoadFromJson(json), "load: ok");

	// 1) passable
	{
		const auto* e = cat.Lookup("Door_1_Flat"); // casse d'origine -> normalisée
		check(e != nullptr, "door: present");
		check(e && e->passable, "door: passable");
		check(e && e->boxes.empty(), "door: pas de boites");
	}
	// 2) une boîte
	{
		const auto* e = cat.Lookup("wall_plaster_straight");
		check(e != nullptr && !e->passable, "wall: present non passable");
		check(e && e->boxes.size() == 1, "wall: 1 boite");
		check(e && std::fabs(e->boxes[0].hx - 1.0f) < 1e-4f, "wall: hx=1.0");
		check(e && std::fabs(e->boxes[0].cy - 1.5f) < 1e-4f, "wall: cy=1.5");
	}
	// 3) multi-boîtes
	{
		const auto* e = cat.Lookup("Wall_Plaster_Door_Flat");
		check(e != nullptr && e->boxes.size() == 2, "doorwall: 2 boites");
	}
	// 4) mesh absent -> nullptr (fallback cylindre)
	check(cat.Lookup("Tree_Oak") == nullptr, "absent: nullptr");

	// 5) JSON invalide -> LoadFromJson renvoie false
	{
		BuildingCollisionCatalog bad;
		check(!bad.LoadFromJson("{ ceci n'est pas du json"), "invalide: load echoue");
	}

	// 6) Catalogue réel (ctest tourne à la racine du dépôt) : la grande porte de l'Oracle
	//    est une boîte pleine (avant : « door » dans le nom -> passage, on la traversait).
	{
		std::ifstream in("game/data/collision/building_pieces.json", std::ios::binary);
		const std::string txt((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
		BuildingCollisionCatalog real;
		check(!txt.empty() && real.LoadFromJson(txt), "reel: building_pieces.json charge");
		const auto* door = real.Lookup("Oracle_Door_Grand");
		check(door != nullptr && !door->passable && door->boxes.size() == 1, "reel: grande porte de l'Oracle pleine");
		check(door && door->boxes.size() == 1 && std::fabs(door->boxes[0].hz - 0.8f) < 1e-4f
				&& std::fabs(door->boxes[0].hx - 5.4f) < 1e-4f, "reel: grande porte 10,8 x 1,6 m");
		check(real.Lookup("Oracle_Hall_Wall") != nullptr, "reel: paroi de la salle toujours au catalogue");
		// 12/12/2026 — cycle lunaire des huit portes : chaque phase existe fermée et ouverte
		// (modèles réutilisables pour l'entrée des raids) ; le catalogue cherche le nom exact,
		// chaque variante doit avoir ses boîtes (sinon « door » redevient un passage).
		for (int phase = 0; phase < 8; ++phase)
		{
			const std::string closedName = "Oracle_Door_Grand_Phase_" + std::to_string(phase);
			const std::string openName = "Oracle_Gate_Grand_Open_Phase_" + std::to_string(phase);
			const auto* closed = real.Lookup(closedName);
			const auto* open = real.Lookup(openName);
			check(closed != nullptr && !closed->passable && closed->boxes.size() == 1, "reel: porte fermee de phase pleine");
			check(open != nullptr && !open->passable && open->boxes.size() == 2, "reel: porte ouverte de phase, deux jambages");
		}
	}

	if (g_fail == 0) std::printf("BuildingCollisionCatalogTests: OK\n");
	return g_fail == 0 ? 0 : 1;
}
