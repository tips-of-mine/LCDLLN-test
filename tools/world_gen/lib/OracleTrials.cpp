// tools/world_gen — LE CHAMP DES ÉPREUVES du camp de l'Oracle (lot 3 de l'atelier du
// propriétaire du 08/12/2026, réponse « une chaîne nouvelle au camp de l'Oracle »).
//
// Un terrain dégagé sur la plaine, au-delà de l'océan de tentes, où le Maître des épreuves
// propose une chaîne de quêtes qui emploie chaque nouvel objectif du moteur de quêtes
// (quests/quest_definitions.json, quêtes `epreuve_*` ; docs/world/QUETES.md §7) :
//
//   Objectif     | Sur le terrain
//   -------------|--------------------------------------------------------------------------
//   explorer     | trois cairns à bannière (points `epreuve_cairn_*`)
//   enquêter     | trois indices à examiner (objets `epreuve_indice_*`)
//   sauver       | la cage d'un pèlerin (objet `epreuve_cage`)
//   interagir    | le levier de la réserve, qui ouvre son coffre (trois potions à livrer)
//   remettre     | les potions au veilleur de la grande porte
//   course       | le fanion d'arrivée, à 200 m (point `epreuve_arrivee`, quête à délai)
//   survivre     | la fosse aux scorpions (point `epreuve_fosse`)
//   défendre     | l'autel de pierre (point `epreuve_autel`, vagues)
//
// Le camp de l'Oracle est un LIEU NEUTRE : ni faune ni monstre à moins de 700 m du rocher
// (test « oracle v1.0.136 »). La fosse et l'autel, où l'on se bat, sont donc sur le PRÉ DES
// ÉPREUVES, hors du camp (745 m), dans l'axe du champ ; tout le reste est sur le champ (505 m).
//
// Plan (repère du terrain : u vers l'extérieur du camp, s à gauche de u ; mètres) :
//
//        s
//     52 |              (cairn nord)
//     40 |           indice a
//     28 |   cage                     indice c
//     22 |                                      . . . . . [autel]   (pré, à 240 m)
//      0 | Maître                              (cairn est)
//    -22 |                                      . . . . . [fosse]   (pré, à 240 m)
//    -28 |   levier, coffre
//    -42 |              indice b
//    -52 |              (cairn sud)
//        +---(-45)---(-25)----0----20----35----52---> u
//
// Tout est posé avec la boîte à outils (Toolbox.h, docs/world/BOITE_A_OUTILS.md).

#include "WorldGenContext.h"
#include "Toolbox.h"

#include <cmath>
#include <string>

namespace tools::world_gen
{
	namespace
	{
		namespace tb = toolbox;

		constexpr double kSiteR = 505.0;      ///< distance du terrain au centre du rocher (tentes ≤ 430 m, bassins à 618 m)
		constexpr double kSiteHalf = 60.0;    ///< rayon du terrain (m)
		constexpr double kRaceArcRad = 0.40;  ///< course : écart d'angle jusqu'à l'arrivée (≈ 200 m à 505 m)
		constexpr double kMeadowR = 745.0;    ///< pré des épreuves (fosse, autel) : hors du lieu neutre (> 700 m)
		constexpr double kMeadowSide = 22.0;  ///< fosse et autel : écart de part et d'autre de l'axe (m)
		constexpr double kMeadowClear = 16.0; ///< rayon libre exigé autour de la fosse et de l'autel (m)

		Vec2 Dir(double a) { return { std::cos(a), std::sin(a) }; }

		/// Distance (m) au bord de la route la plus proche (grille w.roadDist) ; très grande hors grille.
		double RoadGap(const World& w, Vec2 p)
		{
			const int i = w.roadDist.IndexX(p.x), j = w.roadDist.IndexZ(p.z);
			return w.roadDist.InBounds(i, j) ? w.roadDist.At(i, j) : 1e9;
		}
	}

	void BuildOracleTrialGround(World& w, const CityDef& c, double mainAngleRad)
	{
		const Vec2 o = c.center;

		// --- Emplacement : premier secteur libre de la plaine, en tournant à partir du chemin
		//     du sud-ouest (ni tente, ni écurie, ni route, ni eau), arrivée de la course comprise.
		bool found = false;
		double siteAngle = 0.0;
		for (int k = 0; k < 90 && !found; ++k)
		{
			siteAngle = mainAngleRad + 0.40 + 0.07 * k;
			const Vec2 t = o + Dir(siteAngle) * kSiteR;
			const Vec2 finish = o + Dir(siteAngle + kRaceArcRad) * kSiteR;
			found = w.InPlayableBounds(t, kSiteHalf + 40.0) && !w.IsWater(t) && !w.IsOccupied(t, kSiteHalf)
				&& RoadGap(w, t) > kSiteHalf + 6.0
				&& w.InPlayableBounds(finish, 60.0) && !w.IsWater(finish) && !w.IsOccupied(finish, 7.0) && RoadGap(w, finish) > 8.0;
			// Pré des épreuves : fosse et autel de part et d'autre de l'axe, sur un sol presque plat.
			const Vec2 axis = Dir(siteAngle), tangent{ -axis.z, axis.x };
			for (int side = -1; side <= 1 && found; side += 2)
			{
				const Vec2 m = o + axis * kMeadowR + tangent * (side * kMeadowSide);
				found = w.InPlayableBounds(m, 80.0) && !w.IsOccupied(m, kMeadowClear) && RoadGap(w, m) > kMeadowClear;
				const double h = w.HeightAt(m);
				for (int q = 0; q < 8 && found; ++q)
				{
					const Vec2 rim = m + Dir(q * 0.7853981633974483) * 12.0;
					found = !w.IsWater(rim) && std::fabs(w.HeightAt(rim) - h) < 2.0;
				}
			}
		}
		if (!found)
		{
			w.Warn("camp de l'Oracle : aucun secteur libre pour le champ des epreuves (quetes epreuve_* injouables)");
			return;
		}
		const Vec2 site = o + Dir(siteAngle) * kSiteR;
		const Vec2 u = Dir(siteAngle);      // vers l'extérieur du camp
		const Vec2 s{ -u.z, u.x };          // à gauche de u
		/// Point du plan (repère du terrain) -> position GLOBALE.
		auto At = [&](double along, double side) { return site + u * along + s * side; };
		auto Ground = [&](Vec2 p) { return w.HeightAt(p); };
		const std::string id = "epreuve";

		// --- Le Maître des épreuves, son feu et son poteau.
		{
			const Vec2 p = At(-45.0, 0.0);
			InteractableDef d;
			d.x = p.x; d.z = p.z; d.radius = 2.2; d.npc = true;
			d.label = "Maître des épreuves"; d.role = "Maître des épreuves";
			d.message = "Maître des épreuves : Ici, on ne t'appelle pas. On te regarde faire.";
			d.mesh = "models/characters/humains/Male_Peasant/Male_Peasant.glb";
			d.scale = 95.0; d.rotXDeg = -90.0; d.yawDeg = tb::YawFacing(u);
			d.dialogueId = "oracle_maitre_epreuves"; d.npcTargetId = "npc:oracle_maitre_epreuves";
			w.interactables.push_back(std::move(d));
			w.Occupy(p, 1.5);
			tb::Place(w, "feu_de_camp", At(-41.5, 3.5), 0.0, 1.0, id + "_feu_maitre");
			tb::PlaceProp(w, "Signpost_1", At(-43.5, -3.5), tb::YawFacing(u * -1.0), 1.0, tb::kSolid, tb::kCullMedium, 0.3);
			tb::Place(w, "banc", At(-41.0, 6.5), tb::YawFacing(u * -1.0));
		}

		// --- Explorer : trois cairns à bannière.
		{
			struct Cairn { const char* key; const char* name; double along, side; const char* mesh; };
			const Cairn cairns[] = {
				{ "nord", "Cairn du nord", 0.0, 52.0, "Grave_Cairn_1" },
				{ "est", "Cairn de l'est", 52.0, 0.0, "Grave_Cairn_2" },
				{ "sud", "Cairn du sud", 0.0, -52.0, "Grave_Cairn_3" },
			};
			for (const Cairn& k : cairns)
			{
				const Vec2 p = At(k.along, k.side);
				tb::PlaceProp(w, k.mesh, p, 0.0, 1.6, tb::kSolid, tb::kCullMedium, 1.2);
				tb::PlaceProp(w, "Banner_1", p + u * 1.8, tb::YawFacing(u * -1.0), 1.0, 0, tb::kCullMedium);
				tb::PlaceQuestSpot(w, id + "_cairn_" + k.key, k.name, p, Ground(p), 5.0);
			}
		}

		// --- Enquêter : trois indices ; sauver : la cage du pèlerin.
		{
			struct Clue { const char* key; const char* label; const char* message; double along, side; const char* mesh; };
			const Clue clues[] = {
				{ "a", "Besace abandonnée", "Une besace vide. On l'a fouillée à la hâte : les coutures sont arrachées.", -5.0, 40.0, "meshes/props/Bag.gltf" },
				{ "b", "Ossements rongés", "Des os de mouton, rongés. Les traces de dents ne sont pas celles d'un loup.", 10.0, -42.0, "meshes/props/Bones_Scatter_2.gltf" },
				{ "c", "Crâne planté", "Un crâne de bête fiché sur un pieu, tourné vers le rocher. Un avertissement.", 35.0, 30.0, "meshes/props/Trophy_Skull_1.gltf" },
			};
			for (const Clue& k : clues)
			{
				const Vec2 p = At(k.along, k.side);
				tb::PlaceQuestObject(w, id + "_indice_" + k.key, k.label, k.message, p, Ground(p), 30.0 * (k.along + 7.0), k.mesh);
			}
			const Vec2 cage = At(-25.0, 28.0);
			tb::PlaceQuestObject(w, id + "_cage", "Cage du pèlerin",
				"Vous faites sauter le loquet. Le pèlerin vous bénit d'une voix cassée et s'éloigne vers les tentes.",
				cage, Ground(cage), tb::YawFacing(u * -1.0), "meshes/props/Cage_Large.gltf", 3.0);
		}

		// --- Interagir : le levier de la réserve ouvre son coffre (trois potions à livrer). Dans
		//     le monde persistant, les deux se referment seuls : le joueur suivant recommence.
		{
			tb::MechanismSpec chest;
			chest.id = id + "_coffre"; chest.name = "Coffre de la réserve";
			chest.p = At(-25.0, -31.0); chest.groundY = Ground(chest.p); chest.yawDeg = tb::YawFacing(s);
			chest.resetSeconds = 60;
			tb::PlaceLootChest(w, chest, 9010u);
			tb::MechanismSpec lever;
			lever.id = id + "_levier"; lever.name = "Levier de la réserve";
			lever.p = At(-25.0, -27.0); lever.groundY = Ground(lever.p); lever.yawDeg = tb::YawFacing(s * -1.0);
			lever.resetSeconds = 60;
			lever.notice = "Le coffre de la réserve s'ouvre.";
			tb::PlaceLever(w, lever, { chest.id });
			tb::Place(w, "caisse", At(-27.5, -31.5), 15.0);
			tb::Place(w, "tonneau", At(-22.8, -31.8), 0.0);
		}

		// --- Course : le fanion d'arrivée, à ≈ 200 m le long de la plaine.
		{
			const Vec2 finish = o + Dir(siteAngle + kRaceArcRad) * kSiteR;
			tb::PlaceProp(w, "Banner_2", finish, tb::YawFacing(u), 1.3, 0, tb::kCullFar);
			tb::Place(w, "brasero_perche", finish + s * 2.5, 0.0, 1.0, id + "_brasero_arrivee");
			tb::PlaceQuestSpot(w, id + "_arrivee", "Fanion d'arrivée", finish, Ground(finish), 6.0);
			w.Occupy(finish, 4.0);
		}

		// --- Survivre : la fosse aux scorpions, cernée de poteaux à brasero.
		{
			const Vec2 pit = o + u * kMeadowR - s * kMeadowSide; // pré des épreuves, hors du lieu neutre
			for (int k = 0; k < 6; ++k)
			{
				const Vec2 p = pit + Dir(k * 3.14159265358979323846 / 3.0) * 10.5;
				tb::PlaceProp(w, "Arena_Post_Brazier_1", p, 0.0, 1.0, tb::kSolid, tb::kCullMedium, 0.35);
			}
			tb::PlaceLight(w, id + "_fosse", pit, Ground(pit) + 3.0, 16.0, 1.6, 1.0, 0.55, 0.2, "torch");
			tb::PlaceQuestSpot(w, id + "_fosse", "Fosse aux scorpions", pit, Ground(pit), 9.0);
			SpawnerDef mob;
			mob.id = id + "_scorpions"; mob.archetypeId = 165u; mob.position = pit; mob.y = Ground(pit);
			mob.count = 4; mob.respawnSec = 45; mob.leashM = 14.0;
			w.spawners.push_back(std::move(mob));
		}

		// --- Défendre : l'autel de pierre (les vagues sont dans la définition de la quête).
		{
			const Vec2 altar = o + u * kMeadowR + s * kMeadowSide; // pré des épreuves, hors du lieu neutre
			tb::PlaceProp(w, "Altar_Stone_1", altar, tb::YawFacing(u * -1.0), 1.0, tb::kSolid, tb::kCullMedium, 1.4);
			tb::Place(w, "brasero_colonne", altar + s * 4.0, 0.0, 1.0, id + "_brasero_autel_g");
			tb::Place(w, "brasero_colonne", altar - s * 4.0, 0.0, 1.0, id + "_brasero_autel_d");
			tb::PlaceQuestSpot(w, id + "_autel", "Autel de pierre", altar, Ground(altar), 12.0);
		}

		// Les terrains restent dégagés : rien d'autre ne s'y pose ensuite.
		w.Occupy(site, kSiteHalf);
		w.Occupy(o + u * kMeadowR - s * kMeadowSide, kMeadowClear);
		w.Occupy(o + u * kMeadowR + s * kMeadowSide, kMeadowClear);
	}
}
