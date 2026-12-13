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
//   escorter     | la borne du pèlerin et son chariot (escorte `epreuve_pelerin`, lot 3 bis)
//   s'infiltrer  | l'enclos gardé (point `epreuve_enclos`, lot 3 bis)
//   opération    | la lice du reliquaire et ses deux cairns (points `epreuve_reliquaire`,
//                | `epreuve_cairn_aube`, `epreuve_cairn_crepuscule` ; lot 4, docs/world/OPERATIONS.md)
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
#include <vector>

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
		// --- Lot 3 bis (09/12/2026) : escorte et infiltration, plus loin sur le pré (hors du lieu neutre).
		constexpr uint32_t kPilgrimArchetype = 178u;   ///< Pèlerin de la plaine (PNJ escorté)
		/// 10/12/2026 — chariot du pèlerin (objet mobile, model.prop « chariot ») : il suit
		/// son conducteur à pied, sans attelage (décision Q8 b du lot 3 bis).
		constexpr uint32_t kWagonArchetype = 183u;
		constexpr uint32_t kEnclosGuardArchetype = 179u; ///< Garde de l'enclos (infiltration)
		constexpr uint32_t kAmbushArchetype = 162u;    ///< Gobelin pillard (embuscade de l'escorte)
		constexpr double kEscortStart = 50.0;  ///< départ de l'escorte : m au-delà du pré, sur l'axe
		constexpr double kEnclosAlong = 110.0; ///< enclos gardé : m au-delà du pré, le long de l'axe
		constexpr double kEnclosSide = 120.0;  ///< enclos gardé : m à gauche de l'axe
		constexpr double kEnclosHalf = 18.0;   ///< demi-côté de l'enclos (m)
		// --- Lot 4 (10/12/2026) : la lice du reliquaire (opération multifactions), à droite de l'axe.
		constexpr double kLiceAlong = 150.0;   ///< lice : m au-delà du pré, le long de l'axe
		constexpr double kLiceSide = 260.0;    ///< lice : m à droite de l'axe (l'enclos est à gauche)
		constexpr double kLiceCairn = 170.0;   ///< du reliquaire à chaque cairn de livraison (m)
		constexpr double kLiceRadius = 210.0;  ///< rayon de l'aire de l'opération (m)
		constexpr double kLiceDelivery = 6.0;  ///< rayon d'une zone de livraison (m)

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
				// Playtest ORA-01 (12/12/2026) : bannière sur mât plantée (la bannière murale Banner_1,
				// posée au sol, avait sa potence à hauteur de genou et l'étoffe sous terre).
				tb::PlaceProp(w, "Banner_Standing_1", p + u * 1.8, tb::YawFacing(u * -1.0), 1.0, tb::kSolid, tb::kCullMedium, 0.15);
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
			tb::PlaceProp(w, "Banner_Standing_2", finish, tb::YawFacing(u), 1.0, tb::kSolid, tb::kCullFar, 0.15); // ORA-01 : sur mât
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

		// --- Lot 3 bis — Escorter : le pèlerin attend à la borne de départ et gagne la borne des
		//     pèlerins, 185 m plus loin ; des pillards lui tombent dessus à mi-chemin. Le PNJ
		//     n'existe que pendant une escorte (rien n'est posé, sauf les deux bornes).
		{
			const Vec2 start = o + u * (kMeadowR + kEscortStart);
			const std::vector<Vec2> path = {
				start,
				start + u * 60.0 + s * 18.0,
				start + u * 120.0 - s * 14.0,
				start + u * 185.0,
			};
			bool dry = true;
			for (const Vec2& p : path) dry = dry && !w.IsWater(p);
			if (!dry)
			{
				w.Warn("camp de l'Oracle : trajet de l'escorte dans l'eau (quete epreuve_escorte injouable)");
			}
			else
			{
				tb::PlaceProp(w, "Signpost_1", start - s * 2.5, tb::YawFacing(u), 1.0, tb::kSolid, tb::kCullMedium, 0.3);
				tb::Place(w, "torche_perche", start + s * 2.5, 0.0, 1.0, id + "_torche_escorte");
				tb::Place(w, "brasero_perche", path.back() + s * 3.0, 0.0, 1.0, id + "_brasero_borne");
				tb::PlaceProp(w, "Arena_Post_Brazier_1", path.back() - s * 3.0, 0.0, 1.0, tb::kSolid, tb::kCullMedium, 0.35);
				tb::PlaceEscortRoute(w, id + "_pelerin", "le pèlerin", kPilgrimArchetype, path,
					{ QuestAmbushGen{ 2u, kAmbushArchetype, 3u } }, 1.8, kWagonArchetype);
				for (const Vec2& p : path) w.Occupy(p, 5.0);
			}
		}

		// --- Lot 3 bis — S'infiltrer : l'enclos gardé. Quatre gardes (deux postés devant, deux en
		//     ronde sur les flancs et l'arrière) ; le but est le coffre au centre. Les gardes
		//     n'existent que tant qu'un joueur s'y infiltre. Décor bas : le shard ne connaît pas
		//     les murs, rien ne doit laisser croire qu'on est caché derrière une cloison.
		{
			const Vec2 e = o + u * (kMeadowR + kEnclosAlong) + s * kEnclosSide;
			bool dry = !w.IsWater(e);
			for (int q = 0; q < 4 && dry; ++q)
				dry = !w.IsWater(e + Dir(q * 1.5707963267948966) * (kEnclosHalf + 4.0));
			if (!dry)
			{
				w.Warn("camp de l'Oracle : enclos garde dans l'eau (quete epreuve_ombre injouable)");
			}
			else
			{
				auto E = [&](double along, double side) { return e + u * along + s * side; };
				// Coins balisés (torches), caisses et tonneaux bas, coffre du but au centre.
				for (int ca = -1; ca <= 1; ca += 2)
					for (int cs = -1; cs <= 1; cs += 2)
						tb::Place(w, "torche_perche", E(ca * kEnclosHalf, cs * kEnclosHalf), 0.0, 1.0,
							id + "_torche_enclos_" + std::to_string((ca + 1) + (cs + 1) / 2));
				tb::Place(w, "caisse", E(-6.0, 7.0), 20.0);
				tb::Place(w, "caisse", E(7.5, -6.0), 65.0);
				tb::Place(w, "tonneau", E(6.0, 8.5), 0.0);
				tb::Place(w, "tonneau", E(-8.0, -7.5), 0.0);
				tb::PlaceProp(w, "Chest_Wood", E(0.0, 0.0), tb::YawFacing(u * -1.0), 1.0, tb::kSolid, tb::kCullNear, 0.6);
				tb::PlaceLight(w, id + "_enclos", e, Ground(e) + 2.5, 9.0, 1.2, 1.0, 0.6, 0.25, "torch");
				tb::PlaceQuestSpot(w, id + "_enclos", "Coffre de l'enclos", e, Ground(e), 3.0);
				// Regard d'un garde posté : degrés, 0 = +Z, 90 = +X (convention de quest_routes.json).
				auto Yaw = [](Vec2 d) { return std::atan2(d.x, d.z) * 180.0 / 3.14159265358979323846; };
				const std::string zone = id + "_enclos";
				// Deux gardes postés devant (côté camp), regard vers le camp.
				tb::PlaceGuard(w, zone + "_garde_1", zone, kEnclosGuardArchetype, { E(-kEnclosHalf, -6.0) }, Yaw(u * -1.0));
				tb::PlaceGuard(w, zone + "_garde_2", zone, kEnclosGuardArchetype, { E(-kEnclosHalf, 6.0) }, Yaw(u * -1.0));
				// Deux rondes : flanc gauche, puis arrière et flanc droit.
				tb::PlaceGuard(w, zone + "_garde_3", zone, kEnclosGuardArchetype,
					{ E(-10.0, kEnclosHalf), E(14.0, kEnclosHalf) });
				tb::PlaceGuard(w, zone + "_garde_4", zone, kEnclosGuardArchetype,
					{ E(kEnclosHalf, 10.0), E(kEnclosHalf, -kEnclosHalf), E(-10.0, -kEnclosHalf) });
				w.Occupy(e, kEnclosHalf + 6.0);
			}
		}

		// --- Lot 4 — La lice du reliquaire : une opération multifactions (operations/operations.json,
		//     opération `epreuve_reliquaire`). Au centre, le cercle de pierres où repose le
		//     reliquaire (objet unique : le shard le pose là, rien n'est bâti à sa place) ; de part
		//     et d'autre, à 170 m, le cairn de l'Aube et le cairn du Crépuscule, où chaque camp doit
		//     le porter. Les trois points sont des points de quête : le shard en tire les positions.
		{
			const Vec2 lice = o + u * (kMeadowR + kLiceAlong) - s * kLiceSide;
			// Les cairns sont alignés sur la tangente : tous deux à la même distance du camp.
			const Vec2 dawn = lice - s * kLiceCairn;
			const Vec2 dusk = lice + s * kLiceCairn;
			bool fit = true;
			for (const Vec2& p : { lice, dawn, dusk })
				fit = fit && w.InPlayableBounds(p, 20.0) && !w.IsWater(p);
			for (int q = 0; q < 8 && fit; ++q)
				fit = !w.IsWater(lice + Dir(q * 0.7853981633974483) * 9.0);
			if (!fit)
			{
				w.Warn("camp de l'Oracle : lice du reliquaire dans l'eau ou hors carte (operation epreuve_reliquaire injouable)");
			}
			else
			{
				// Le cercle : six pierres runiques, quatre braseros, une lumière au centre.
				for (int q = 0; q < 6; ++q)
				{
					const Vec2 d = Dir(q * 1.0471975511965976);
					tb::PlaceProp(w, "Rune_Stone_1", lice + d * 7.5, tb::YawFacing(d * -1.0), 1.0, tb::kSolid, tb::kCullMedium, 0.5);
				}
				for (int q = 0; q < 4; ++q)
					tb::Place(w, "brasero_colonne", lice + Dir(0.7853981633974483 + q * 1.5707963267948966) * 11.0, 0.0, 1.0,
						id + "_brasero_lice_" + std::to_string(q));
				tb::PlaceLight(w, id + "_lice", lice, Ground(lice) + 2.5, 10.0, 1.3, 0.75, 0.85, 1.0, "torch");
				tb::PlaceQuestSpot(w, id + "_reliquaire", "Lice du reliquaire", lice, Ground(lice), kLiceRadius);
				// Les deux cairns de livraison : cairn, bannière, brasero, et un fanion vers la lice.
				struct Goal { const char* key; const char* name; Vec2 p; const char* cairn; const char* banner; };
				const Goal goals[] = {
					{ "aube", "Cairn de l'Aube", dawn, "Grave_Cairn_1", "Banner_Standing_1" }, // ORA-01 : sur mât
					{ "crepuscule", "Cairn du Crépuscule", dusk, "Grave_Cairn_3", "Ritual_Banner_1" },
				};
				for (const Goal& g : goals)
				{
					const Vec2 toLice = (lice - g.p) * (1.0 / kLiceCairn);
					tb::PlaceProp(w, g.cairn, g.p, tb::YawFacing(toLice), 1.3, tb::kSolid, tb::kCullMedium, 1.1);
					tb::PlaceProp(w, g.banner, g.p + u * 2.6, tb::YawFacing(toLice), 1.0, tb::kSolid, tb::kCullMedium, 0.3);
					tb::Place(w, "brasero_perche", g.p - u * 2.6, 0.0, 1.0, id + "_brasero_cairn_" + g.key);
					tb::PlaceQuestSpot(w, id + std::string("_cairn_") + g.key, g.name, g.p, Ground(g.p), kLiceDelivery);
					w.Occupy(g.p, kLiceDelivery + 3.0);
				}
				// Repères du suivi : chaque mission mène d'abord au reliquaire.
				for (const char* mission : { "aube", "crepuscule", "veille" })
					tb::PlaceQuestPoi(w, "operation:" + id + "_reliquaire:" + mission, lice);
				w.Occupy(lice, 14.0);
			}
		}

		// Les terrains restent dégagés : rien d'autre ne s'y pose ensuite.
		w.Occupy(site, kSiteHalf);
		w.Occupy(o + u * kMeadowR - s * kMeadowSide, kMeadowClear);
		w.Occupy(o + u * kMeadowR + s * kMeadowSide, kMeadowClear);
	}
}
