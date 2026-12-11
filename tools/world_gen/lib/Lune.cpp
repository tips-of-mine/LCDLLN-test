// tools/world_gen — LA LUNE (lore v1.0.149, décisions du propriétaire du 06/12/2026 ;
// docs/world/PORTAILS.md, LORE_BD §16.75) : base principale de la Lune Noire, carte de
// 9 cellules reliée aux Royaumes par l'arche de la Tour Carrée.
//
// Ce module pose, à partir des POI du master de la Lune (game/data/world/lune/world_master.json) :
//   - ARCHE DE LA TERRASSE DES VERS (POI `portail` relié à `royaumes:poi_arche`) : arche
//     gothique, vortex vert (« cercle de flammes vertes », BD-A5 p.12), anneau de piliers
//     d'ocre (« terrasse aux piliers jaunes », BD-A5 p.3-4 : réinterprétation générique),
//     aire de pose des grands vers (os, mangeoires, chaînes), caisses venues de la Terre,
//     maîtresse des vers (PNJ de quête) et grands vers d'ambiance ;
//   - PALAIS DE LA LUNE NOIRE (`palais_lunaire`) : enceinte et tours d'angle, salle du trône
//     (colonnes torsadées, estrade, PNJ Haazheel Thorn sans combat), cœur des prières
//     (anneau de piliers, statues encapuchonnées), grande bibliothèque et ses ARCHIVES
//     INTERDITES (salle cachée derrière une bibliothèque), réfectoire ; gardes en faction ;
//   - SERRES (`serre`), QUARTIER DES LÉGIONS et AVANT-POSTES (`caserne`), OBÉLISQUES DE
//     PRIÈRE (`obelisque`), NID DES VERS (`nid_vers` : ver-mère, rencontre forte),
//     BELVÉDÈRE (`belvedere`), salles (`salle` : citernes de glace, mine de cristal) ;
//   - PETITS LIEUX LUNAIRES tous les ≈ 300 m (squelettes de vers, éboulis, caisses perdues,
//     pierres de prière, petits impacts, bivouacs de patrouille) : un point d'intérêt toutes
//     les 30 à 60 s de marche (gabarit « case de 10 km »).
// Et, dans les Royaumes, l'ARCHE AU CŒUR DE LA TOUR CARRÉE (BuildTowerArchPortal).
//
// Aucun asset nouveau : pièces du kit (meshes/props/). Les éléments « signature » de la BD
// (blason, trône d'Haazheel) ne sont pas reproduits : formes génériques. Toutes les formes
// sont déterministes (graine du monde + id du POI). Sans effet hors de la Lune (sauf l'arche
// de la Tour, appelée par Landmarks.cpp).

#include "WorldGenContext.h"
#include "Toolbox.h"
#include "Random.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace tools::world_gen
{
	namespace
	{
		constexpr double kPi = 3.141592653589793;
		constexpr uint8_t kSolid = 1u, kPiece = 2u, kOccluder = 4u; ///< bits de ScatterInstance::flags
		constexpr double kWallH = 3.12; ///< hauteur d'un mur modulaire (m, échelle 1)
		/// Vert des flammes de l'arche (lumières et braseros), rgb [0, 1].
		constexpr double kGreen[3] = { 0.30, 1.0, 0.45 };

		double YawAlong(Vec2 d) { return std::atan2(-d.z, d.x) * 180.0 / kPi; }   ///< axe X local vers d
		double YawFacing(Vec2 f) { return std::atan2(-f.x, -f.z) * 180.0 / kPi; } ///< axe -Z local vers f
		Vec2 Perp(Vec2 d) { return { -d.z, d.x }; }
		Vec2 Unit(Vec2 d)
		{
			const double l = std::hypot(d.x, d.z);
			return l > 1e-9 ? d * (1.0 / l) : Vec2{ 0.0, 1.0 };
		}

		/// Générateur déterministe propre à un POI (graine du monde + id + sel).
		Rng PoiRng(const World& w, const std::string& id, uint64_t salt)
		{
			return Rng(Hash(w.master.seed, HashString(id.c_str()), salt));
		}

		/// Pose une pièce de meshes/props/ à \p y mètres au-dessus de la heightmap finale.
		/// \p solid : collision (murs et sols : catalogue des pièces de bâtiment ; le reste :
		/// cylindre). Les murs occultent la caméra. Effet de bord : w.scatter.
		void Piece(World& w, const char* mesh, Vec2 p, double y, double yaw, double scale, bool solid, double tilt = 0.0)
		{
			ScatterDef s;
			s.mesh = std::string("meshes/props/") + mesh + ".gltf";
			s.position = p; s.yOffset = y; s.yawDeg = yaw; s.scale = scale; s.tiltDeg = tilt;
			const std::string m(mesh);
			const bool wall = m.rfind("Wall_", 0) == 0;
			const bool piece = wall || m.rfind("Floor_", 0) == 0;
			s.flags = solid ? static_cast<uint8_t>(kSolid | (piece ? kPiece : 0u) | (wall ? kOccluder : 0u)) : 0u;
			s.cullClass = wall || m.rfind("Roof_", 0) == 0 || m.rfind("Portal_", 0) == 0 || m.rfind("Pillar_", 0) == 0 ? 0 : 1;
			w.scatter.push_back(std::move(s));
		}

		/// Lumière ponctuelle (jour et nuit) de couleur \p rgb à \p y m au-dessus du sol.
		void Light(World& w, const std::string& id, Vec2 p, double y, double radius, double intensity, const double rgb[3])
		{
			PointLightDef L;
			L.id = id; L.position = p; L.y = w.HeightAt(p) + y;
			L.radiusM = radius; L.intensity = intensity; L.r = rgb[0]; L.g = rgb[1]; L.b = rgb[2];
			w.pointLights.push_back(std::move(L));
		}

		/// Spawner de créature (ou de PNJ posté si \p post) au sol en \p p.
		void Spawn(World& w, const std::string& id, uint32_t archetype, Vec2 p, uint32_t count, uint32_t respawnSec,
			double leashM, const char* routine = "", Vec2 face = {}, bool post = false)
		{
			SpawnerDef s;
			s.id = id; s.archetypeId = archetype; s.position = p; s.y = w.HeightAt(p) + 0.05;
			s.count = count; s.respawnSec = respawnSec; s.leashM = leashM;
			s.routineKind = routine;
			if (std::string(routine) == "wander") { s.wanderRadiusM = leashM * 0.8; s.pauseMinSec = 3.0; s.pauseMaxSec = 9.0; s.schedule = "always"; }
			if (post) { s.hasFacePoint = true; s.facePoint = face; s.schedule = "always"; }
			w.spawners.push_back(std::move(s));
		}

		/// PNJ de quête ou d'ambiance statique (interactible) en \p p, tourné vers \p face.
		void Npc(World& w, Vec2 p, Vec2 face, const char* label, const char* role, const char* msg, bool female,
			const char* dialogue, const char* target)
		{
			InteractableDef d;
			d.x = p.x; d.z = p.z; d.radius = 2.0; d.npc = true;
			d.label = label; d.role = role; d.message = msg;
			d.mesh = female ? "models/characters/humains/Female_Ranger/Female_Ranger.glb"
				: "models/characters/humains/Male_Ranger/Male_Ranger.glb";
			d.scale = 95.0; d.rotXDeg = -90.0; d.yawDeg = YawFacing(face);
			d.dialogueId = dialogue; d.npcTargetId = target;
			w.interactables.push_back(std::move(d));
			w.Occupy(p, 1.5);
		}

		/// Vortex vert (voyage entre cartes) sur le déclencheur d'un portail, face à \p facing.
		void TravelVortex(World& w, const PoiDef& p, Vec2 c, Vec2 facing, double radiusM)
		{
			VortexDef v;
			v.position = c; v.groundY = w.HeightAt(c) + 0.02; v.yawDeg = YawFacing(facing);
			v.radiusM = radiusM; v.kind = VortexDef::Kind::Voyage;
			v.requiredQuests = p.requiredQuests; v.freeFactions = p.freeFactions;
			w.vortices.push_back(std::move(v));
		}

		/// Mur droit de \p a à \p b (segments de 2 m mis à l'échelle), \p levels étages, de la
		/// famille \p family (« UnevenBrick », « Sandstone »…). \p doorAt : index du segment
		/// ouvert au rez-de-chaussée (porte franchissable), −1 = aucun ; \p gapAt : segment
		/// absent sur toute la hauteur (passage dérobé), −1 = aucun. Effet de bord : w.scatter.
		void WallLine(World& w, Vec2 a, Vec2 b, int levels, const std::string& family, int doorAt = -1, int gapAt = -1)
		{
			const double len = std::hypot(b.x - a.x, b.z - a.z);
			if (len < 1.0) return;
			const int n = std::max(1, static_cast<int>(std::lround(len / 2.0)));
			const double s = len / n / 2.0;
			const Vec2 d = (b - a) * (1.0 / len);
			const std::string straight = "Wall_" + family + "_Straight", door = "Wall_" + family + "_Door_Round";
			for (int k = 0; k < n; ++k)
			{
				if (k == gapAt) continue;
				const Vec2 p = a + d * ((k + 0.5) * 2.0 * s);
				for (int lv = 0; lv < levels; ++lv)
				{
					const std::string& mesh = (lv == 0 && k == doorAt) ? door : straight;
					Piece(w, mesh.c_str(), p, lv * kWallH * s, YawAlong(d), s, true);
				}
			}
		}

		/// Sol de dalles (pièces Floor_Brick de 2 m, dessus marchable) sur le rectangle local
		/// [x0, x1] × [y0, y1] du repère (o, u, v). Effet de bord : w.scatter.
		void Floor(World& w, Vec2 o, Vec2 u, Vec2 v, double x0, double x1, double y0, double y1)
		{
			for (double x = x0 + 1.0; x < x1; x += 2.0)
				for (double y = y0 + 1.0; y < y1; y += 2.0)
					Piece(w, "Floor_Brick", o + u * x + v * y, 0.02, YawAlong(u), 1.0, true);
		}

		/// Pilier carré d'ocre (« piliers jaunes ») : quatre murs de grès de 1 m, \p levels
		/// étages de 1,56 m, couronnés d'une tourelle d'angle ocre. Effet de bord : w.scatter.
		void OchrePillar(World& w, Vec2 c, int levels)
		{
			const double s = 0.5, half = 0.5;
			const Vec2 dirs[4] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } };
			for (int lv = 0; lv < levels; ++lv)
				for (int k = 0; k < 4; ++k)
				{
					const Vec2 n = dirs[k];
					Piece(w, "Wall_Sandstone_Straight", c + n * half, lv * kWallH * s, YawAlong(Perp(n)), s, true);
				}
			Piece(w, "Turret_Corner_Ochre_1", c, levels * kWallH * s, 0.0, 0.45, false);
		}

		/// Direction unitaire de \p from vers la ville la plus proche de la cellule (ou +Z).
		Vec2 TowardNearestCity(const World& w, Vec2 from)
		{
			double best = 1e18;
			Vec2 dir{ 0.0, 1.0 };
			for (const CityDef& c : w.cities)
			{
				const double d = std::hypot(c.center.x - from.x, c.center.z - from.z);
				if (d > 1.0 && d < best) { best = d; dir = Unit(c.center - from); }
			}
			return dir;
		}

		// ------------------------------------------------------------------ arche lunaire

		/// Arche de la Terrasse des Vers (portail relié) : voir l'en-tête. Arrivée posée devant
		/// l'arche, côté palais. Effet de bord : w.scatter, w.pointLights, w.vortices,
		/// w.spawners, w.interactables, \p p.arrival.
		void BuildLunarArchTerrace(World& w, PoiDef& p)
		{
			Rng rng = PoiRng(w, p.id, 7301);
			const Vec2 c = p.center;
			const Vec2 f = TowardNearestCity(w, c);
			const Vec2 side = Perp(f);
			// Arche gothique (6,4 × 9,6 m) : on la franchit, sans collision au centre.
			Piece(w, "Portal_Gothic_1", c, 0.0, YawAlong(side), 1.0, false);
			TravelVortex(w, p, c, f, std::min(2.5, p.portalRadiusM));
			Light(w, p.id + "_arche", c, 4.5, 18.0, 3.5, kGreen);
			p.hasArrival = true;
			p.arrival = c + f * std::max(6.0, p.portalRadiusM + 3.5);
			// Anneau de 12 piliers d'ocre (r = 17 m), ouvert vers le palais (deux piliers ôtés).
			for (int k = 0; k < 12; ++k)
			{
				const double a = k * 2.0 * kPi / 12.0;
				const Vec2 d{ std::cos(a), std::sin(a) };
				if (d.x * f.x + d.z * f.z > 0.9) continue; // ouverture côté palais
				OchrePillar(w, c + d * 17.0, 6);
			}
			// Braseros aux flammes vertes autour de l'arche.
			for (int k = 0; k < 4; ++k)
			{
				const double a = (k + 0.5) * kPi / 2.0;
				const Vec2 q = c + Vec2{ std::cos(a), std::sin(a) } * 7.5;
				Piece(w, "Brazier_Column_1", q, 0.0, rng.Range(0.0, 360.0), 1.0, true);
				Light(w, p.id + "_brasero_" + std::to_string(k), q, 2.2, 9.0, 2.0, kGreen);
			}
			// Aire de pose des grands vers (au-delà de l'anneau, à l'opposé du palais) : sol fendu,
			// os, crânes de bête, mangeoires de pierre, pieux et chaînes d'amarrage.
			const Vec2 nest = c - f * 34.0;
			Piece(w, "Ground_Cracked_1", nest, 0.02, rng.Range(0.0, 360.0), 3.0, false);
			for (int k = 0; k < 6; ++k)
			{
				const double a = rng.Range(0.0, 2.0 * kPi), d = rng.Range(4.0, 13.0);
				const Vec2 q = nest + Vec2{ std::cos(a), std::sin(a) } * d;
				static const char* bones[] = { "Bones_Scatter_1", "Bones_Scatter_2", "Bones_Scatter_3" };
				Piece(w, bones[k % 3], q, 0.0, rng.Range(0.0, 360.0), rng.Range(1.0, 1.6), false);
			}
			Piece(w, "Skull_Beast_1", nest + side * 6.0, 0.0, YawFacing(f), 1.8, true);
			for (int k = -1; k <= 1; ++k)
			{
				Piece(w, "Trough_Stone_1", nest + side * (k * 7.0) + f * 9.0, 0.0, YawAlong(side), 1.6, true);
				Piece(w, "Chain_Hook_1", nest + side * (k * 9.0) - f * 10.0, 0.0, YawAlong(side), 1.4, true);
			}
			Piece(w, "Cage_Large", nest + side * -12.0, 0.0, YawAlong(f), 1.2, true);
			// Récit par le décor : vivres et matériaux venus de la Terre par l'arche.
			const Vec2 depot = c + side * 11.0 + f * 4.0;
			Piece(w, "Prop_Wagon_Loaded", depot, 0.0, YawAlong(f), 1.0, true);
			for (int k = 0; k < 6; ++k)
				Piece(w, k % 2 ? "Barrel" : "Chest_Wood", depot + side * (2.5 + 1.2 * k) + f * rng.Range(-1.5, 1.5), 0.0,
					rng.Range(0.0, 360.0), 1.0, true);
			// Maîtresse des vers (quêtes de départ de la Lune Noire) et grands vers d'ambiance.
			Npc(w, nest + f * 15.0 + side * 3.0, f * -1.0, "Morgwen", "Maitresse des vers",
				"Morgwen : Les vers sentent la peur. Ne leur en donne pas.", true, "lune_maitresse_vers", "npc:lune_morgwen");
			Spawn(w, p.id + "_grands_vers", 180, nest, 2, 300, 20.0, "wander");
			w.Occupy(c, 22.0);
			w.Occupy(nest, 16.0);
		}

		// ------------------------------------------------------------------ palais

		/// Palais de la Lune Noire, repère local (o ; u vers la cité, v à gauche). Voir l'en-tête.
		/// Effet de bord : w.scatter, w.pointLights, w.spawners, w.interactables.
		void BuildLunarPalace(World& w, const PoiDef& p)
		{
			Rng rng = PoiRng(w, p.id, 7311);
			const Vec2 o = p.center;
			const Vec2 u = TowardNearestCity(w, o);
			const Vec2 v = Perp(u);
			auto at = [&](double x, double y) { return o + u * x + v * y; };
			const std::string stone = "UnevenBrick";
			const double violet[3] = { 0.62, 0.38, 1.0 };
			const double warm[3] = { 1.0, 0.62, 0.30 };

			// Enceinte (70 × 64 m) : trois étages, portail au milieu de la façade, tours d'angle.
			WallLine(w, at(30, 32), at(30, 2.5), 3, stone);
			WallLine(w, at(30, -2.5), at(30, -32), 3, stone);
			WallLine(w, at(-40, 32), at(-40, -32), 3, stone);
			WallLine(w, at(30, 32), at(-40, 32), 3, stone);
			WallLine(w, at(30, -32), at(-40, -32), 3, stone);
			for (const double x : { 30.0, -40.0 })
				for (const double y : { 32.0, -32.0 })
					Piece(w, "Turret_Corner_1", at(x, y), 3 * kWallH, YawAlong(u), 1.4, false);
			Piece(w, "Gate_City_Iron_1", at(30, 0), 0.0, YawAlong(v), 1.0, false);
			for (const double y : { 3.6, -3.6 })
			{
				Piece(w, "Brazier_Column_1", at(33, y), 0.0, 0.0, 1.0, true);
				Light(w, p.id + "_portail_" + std::to_string(y > 0 ? 0 : 1), at(33, y), 2.2, 9.0, 2.0, kGreen);
			}
			// Gardes en faction au portail (hostiles aux non-membres : garde lunaire).
			Spawn(w, p.id + "_garde_portail_0", 261, at(35, 5.5), 1, 120, 10.0, "post", at(60, 5.5), true);
			Spawn(w, p.id + "_garde_portail_1", 261, at(35, -5.5), 1, 120, 10.0, "post", at(60, -5.5), true);
			Floor(w, o, u, v, -40, 30, -32, 32);

			// SALLE DU TRÔNE (40 × 18 m, 4 étages), porte vers la cour.
			WallLine(w, at(10, 9), at(10, -9), 4, stone, 4); // porte au milieu (segment 4 sur 9)
			WallLine(w, at(-30, 9), at(-30, -9), 4, stone);
			WallLine(w, at(10, 9), at(-30, 9), 4, stone);
			WallLine(w, at(10, -9), at(-30, -9), 4, stone);
			Piece(w, "Portal_Gothic_1", at(10.6, 0), 0.0, YawAlong(v), 0.75, false);
			for (double x = -24.0; x <= 6.0; x += 7.5)
				for (const double y : { 5.5, -5.5 })
					Piece(w, "Column_Twisted_Giant_1", at(x, y), 0.0, rng.Range(0.0, 360.0), 0.55, true);
			for (double x = -22.0; x <= 8.0; x += 3.0)
				Piece(w, "Carpet_Runner_1", at(x, 0), 0.03, YawAlong(u), 1.0, false);
			Piece(w, "Throne_Dais_Imperial_1", at(-26.0, 0), 0.0, YawFacing(u), 0.9, true);
			Piece(w, "Throne_Wood_1", at(-27.0, 0), 1.0, YawFacing(u), 1.1, true);
			for (const double x : { -18.0, -2.0 })
				for (const double y : { 7.4, -7.4 })
				{
					Piece(w, "Brazier_Column_1", at(x, y), 0.0, 0.0, 1.0, true);
					Light(w, p.id + "_trone_" + std::to_string(static_cast<int>(x)) + (y > 0 ? "g" : "d"), at(x, y), 2.2, 11.0, 2.2, kGreen);
				}
			for (const double y : { 8.6, -8.6 })
				Piece(w, "Banner_1_Cloth", at(-12.0, y), 4.0, YawAlong(u), 1.4, false);
			Npc(w, at(-24.5, 0), u, "Haazheel Thorn", "Seigneur de la Lune Noire",
				"Haazheel Thorn : La Terre n'est qu'un reflet. Ici, tout m'obeit.", false, "lune_haazheel", "npc:lune_haazheel");

			// CŒUR DES PRIÈRES (à gauche) : anneau de piliers, statues encapuchonnées, sphère.
			const Vec2 heart = at(-10, 21);
			for (int k = 0; k < 8; ++k)
			{
				const double a = k * 2.0 * kPi / 8.0;
				const Vec2 q = heart + Vec2{ std::cos(a), std::sin(a) } * 7.0;
				Piece(w, "Pillar_Gothic_1", q, 0.0, YawFacing(heart - q), 0.5, true);
				if (k % 2 == 0)
					Piece(w, "Statue_Hall_Hooded_1", heart + Vec2{ std::cos(a + 0.4), std::sin(a + 0.4) } * 5.2, 0.0,
						YawFacing(heart - q), 0.9, true);
				Piece(w, "CandleStick_Stand", heart + Vec2{ std::cos(a + 0.2), std::sin(a + 0.2) } * 3.2, 0.0, 0.0, 1.0, false);
			}
			Piece(w, "Table_Stone_1", heart, 0.0, 0.0, 1.0, true);
			Piece(w, "CrystalBall_1", heart, 1.0, 0.0, 1.6, false);
			Light(w, p.id + "_coeur", heart, 2.4, 12.0, 2.6, violet);

			// GRANDE BIBLIOTHÈQUE (à droite, 20 × 14 m, 3 étages), porte vers la salle du trône,
			// et ARCHIVES INTERDITES derrière son mur du fond : un pan manquant masqué par une
			// bibliothèque sans collision (secret : rien ne l'annonce).
			WallLine(w, at(0, -14), at(-20, -14), 3, stone, 5);
			WallLine(w, at(0, -14), at(0, -28), 3, stone);
			WallLine(w, at(0, -28), at(-28, -28), 3, stone);
			WallLine(w, at(-20, -14), at(-20, -28), 3, stone, -1, 2);           // passage dérobé (segment 2)
			WallLine(w, at(-20, -14), at(-28, -14), 3, stone);
			WallLine(w, at(-28, -14), at(-28, -28), 3, stone);
			for (double x = -2.5; x >= -17.5; x -= 3.0)
				for (const double y : { -16.0, -26.0 })
					Piece(w, "Bookcase_Tall_1", at(x, y), 0.0, YawFacing(v * (y > -20 ? -1.0 : 1.0)), 1.0, true);
			Piece(w, "Bookcase_Tall_1", at(-19.4, -19.0), 0.0, YawFacing(u), 1.0, false); // masque du passage
			for (int k = 0; k < 3; ++k)
			{
				const Vec2 q = at(-5.0 - 5.0 * k, -21.0);
				Piece(w, "Desk_Scribe_1", q, 0.0, YawFacing(u), 1.0, true);
				Piece(w, "Quill_Inkwell_1", q, 0.9, 0.0, 1.0, false);
				Piece(w, "Book_Stack_1", q + u * 0.4, 0.9, rng.Range(0.0, 360.0), 1.0, false);
			}
			Piece(w, "Armillary_Sphere_1", at(-4.0, -25.0), 0.0, 0.0, 1.0, true);
			Piece(w, "Map_Table_1", at(-15.0, -21.0), 0.0, YawAlong(u), 1.0, true);
			Light(w, p.id + "_bibliotheque", at(-10, -21), 3.0, 12.0, 1.6, warm);
			// Archives interdites : trésor, papiers, coffre scellé, chandelles.
			const Vec2 vault = at(-24, -21);
			Piece(w, "Treasure_Pile_1", vault, 0.0, rng.Range(0.0, 360.0), 0.8, true);
			Piece(w, "Chest_Wood", vault + v * 3.0, 0.0, YawFacing(u), 1.0, true);
			Piece(w, "Paper_Stack_2", vault - v * 3.0, 0.0, 0.0, 1.0, false);
			Piece(w, "Book_Stack_2", vault + u * 2.5, 0.0, 0.0, 1.0, false);
			Piece(w, "Sconce_Candle_5", vault - u * 3.5, 1.8, YawFacing(u), 1.0, false);
			Light(w, p.id + "_archives", vault, 2.0, 7.0, 1.2, violet);

			// RÉFECTOIRE (à l'avant droite, 14 × 16 m, 2 étages), porte vers la cour.
			WallLine(w, at(26, -12), at(12, -12), 2, stone, 3);
			WallLine(w, at(26, -12), at(26, -28), 2, stone);
			WallLine(w, at(12, -12), at(12, -28), 2, stone);
			WallLine(w, at(26, -28), at(12, -28), 2, stone);
			for (int k = 0; k < 3; ++k)
			{
				const Vec2 q = at(19.0, -16.5 - 4.5 * k);
				Piece(w, "Table_Carved_Long_1", q, 0.0, YawAlong(u), 1.0, true);
				Piece(w, "Bench", q + v * 1.4, 0.0, YawAlong(u), 1.0, true);
				Piece(w, "Bench", q - v * 1.4, 0.0, YawAlong(u), 1.0, true);
				Piece(w, k % 2 ? "FoodPlatter_1" : "Goblet_Metal_1", q, 0.85, rng.Range(0.0, 360.0), 1.0, false);
			}
			Piece(w, "Fireplace_Arch_1", at(25.2, -22.0), 0.0, YawFacing(u * -1.0), 1.0, true);
			Light(w, p.id + "_refectoire", at(19, -21), 2.6, 11.0, 1.8, warm);

			// Cour : statues, bannières sur mâts, poste de garde intérieur.
			for (const double y : { 16.0, -9.5 })
				Piece(w, "Pennant_Pole_1", at(22.0, y), 0.0, rng.Range(0.0, 360.0), 1.2, true);
			Piece(w, "Statue_Garden_1", at(20.0, 22.0), 0.0, YawFacing(u * -1.0), 1.1, true);
			Spawn(w, p.id + "_garde_cour", 261, at(14.0, 18.0), 2, 120, 18.0, "wander");
			w.Occupy(o, 52.0);
		}

		// ------------------------------------------------------------------ autres lieux

		/// Serres sous coupole (vivres de la capitale) ; \p abandoned : serre abandonnée
		/// (secret : verre brisé, cultures mortes, os). Effet de bord : w.scatter, lumières.
		void BuildGreenhouses(World& w, const PoiDef& p, bool abandoned)
		{
			Rng rng = PoiRng(w, p.id, 7321);
			const Vec2 c = p.center;
			const double warm[3] = { 1.0, 0.78, 0.45 };
			const int domes = abandoned ? 2 : 4;
			for (int k = 0; k < domes; ++k)
			{
				const double a = k * 2.0 * kPi / domes + 0.4;
				const Vec2 q = c + Vec2{ std::cos(a), std::sin(a) } * 14.0;
				Piece(w, "Gazebo_Rotunda_1", q, 0.0, rng.Range(0.0, 360.0), 1.6, true);
				for (int j = 0; j < 6; ++j)
				{
					const Vec2 r = q + Vec2{ rng.Range(-3.0, 3.0), rng.Range(-3.0, 3.0) };
					static const char* crops[] = { "Crop_Barley_1", "Crop_Wheat_1", "Crop_Vine_1" };
					Piece(w, abandoned ? "DeadTree_1" : crops[j % 3], r, 0.0, rng.Range(0.0, 360.0), abandoned ? 0.25 : 0.9, false);
				}
				if (!abandoned) Light(w, p.id + "_dome_" + std::to_string(k), q, 3.0, 10.0, 1.4, warm);
			}
			Piece(w, "Trough_Stone_1", c, 0.0, rng.Range(0.0, 360.0), 1.2, true);
			Piece(w, abandoned ? "Ruin_Wall_2" : "Barrel_Holder", c + Vec2{ 4.0, 2.0 }, 0.0, rng.Range(0.0, 360.0), 1.0, true);
			if (abandoned)
			{
				Piece(w, "Bones_Scatter_2", c + Vec2{ -3.0, 1.5 }, 0.0, rng.Range(0.0, 360.0), 1.0, false);
				Piece(w, "Ruin_Wall_1", c + Vec2{ 9.0, -6.0 }, 0.0, rng.Range(0.0, 360.0), 1.0, true);
				Piece(w, "Doll_Rag_1", c + Vec2{ -1.0, -2.0 }, 0.0, rng.Range(0.0, 360.0), 1.0, false);
			}
			w.Occupy(c, 22.0);
		}

		/// Quartier des Légions ou avant-poste (\p outpost) : mannequins, râteliers, palissade,
		/// tambour de guerre, feu de camp, gardes en patrouille. Effet de bord : w.scatter, spawners.
		void BuildLegionCamp(World& w, const PoiDef& p, bool outpost)
		{
			Rng rng = PoiRng(w, p.id, 7331);
			const Vec2 c = p.center;
			const double R = outpost ? 14.0 : 24.0;
			for (int k = 0; k < (outpost ? 10 : 18); ++k)
			{
				const double a = k * 2.0 * kPi / (outpost ? 10 : 18);
				if (k % 6 == 0) continue; // entrées
				Piece(w, "Palisade_Stake_1", c + Vec2{ std::cos(a), std::sin(a) } * R, 0.0, YawAlong(Vec2{ -std::sin(a), std::cos(a) }), 1.0, true);
			}
			for (int k = 0; k < (outpost ? 3 : 8); ++k)
			{
				const Vec2 q = c + Vec2{ -R * 0.5 + 2.5 * k, R * 0.35 };
				Piece(w, "Dummy", q, 0.0, YawFacing(Vec2{ 0, -1 }), 1.0, true);
			}
			Piece(w, "WeaponStand", c + Vec2{ R * 0.4, -R * 0.3 }, 0.0, 0.0, 1.0, true);
			Piece(w, "ArmorStand_1", c + Vec2{ R * 0.4, -R * 0.1 }, 0.0, 0.0, 1.0, true);
			Piece(w, "WarDrum_1", c + Vec2{ -R * 0.4, -R * 0.3 }, 0.0, rng.Range(0.0, 360.0), 1.0, true);
			Piece(w, "Banner_2_Cloth", c + Vec2{ 0.0, -R * 0.6 }, 0.0, 0.0, 1.3, false);
			Piece(w, "Campfire_Spit_1", c, 0.0, rng.Range(0.0, 360.0), 1.0, true);
			const double fire[3] = { 1.0, 0.6, 0.25 };
			Light(w, p.id + "_feu", c, 1.2, 9.0, 1.8, fire);
			if (!outpost)
			{
				for (int k = 0; k < 2; ++k)
					Piece(w, "Tent_Pavilion_1", c + Vec2{ (k ? 1.0 : -1.0) * R * 0.55, -R * 0.55 }, 0.0, rng.Range(0.0, 360.0), 1.0, true);
				// 10/12/2026 — kit d'ambiance « caserne » (docs/world/BOITE_A_OUTILS.md §9), posé EN
				// PLUS : râtelier, boucliers, lances et étendards adossés à la palissade nord, table
				// de guerre et pas de tir devant (10 × 7 m, entre la palissade et les mannequins).
				// Sans paillasses : la légion dort sous ses tentes.
				namespace tb = tools::world_gen::toolbox;
				tb::KitFrame frame;
				frame.origin = c + Vec2{ 0.0, R - 1.5 }; frame.into = Vec2{ 0.0, -1.0 }; frame.right = Vec2{ 1.0, 0.0 };
				const std::vector<tb::KitItem> barracks = tb::BarracksKit(/*withBeds*/ false);
				tb::PlaceKit(w, frame, barracks, p.id + "_caserne");
			}
			Spawn(w, p.id + "_legion", 261, c, outpost ? 2u : 4u, 150, R + 10.0, "wander");
			w.Occupy(c, R + 2.0);
		}

		/// Obélisques de prière : cinq obélisques en cercle autour d'une pierre levée, chandeliers.
		void BuildObelisks(World& w, const PoiDef& p)
		{
			Rng rng = PoiRng(w, p.id, 7341);
			const Vec2 c = p.center;
			// 10/12/2026 — kit d'ambiance « temple » (docs/world/BOITE_A_OUTILS.md §9), sans idole :
			// la pierre levée du centre tient sa place. Coupes, braseros froids, bannières,
			// encensoirs, cercle rituel et cierges, tous à moins de 5,5 m du centre (les
			// obélisques sont à 11 m, les chandeliers à 6 m).
			{
				namespace tb = tools::world_gen::toolbox;
				tb::KitFrame frame;
				frame.into = Vec2{ 0.0, 1.0 }; frame.right = Vec2{ 1.0, 0.0 };
				frame.origin = c - frame.into * 1.0; // la place de l'idole (u = 1) tombe sur la pierre
				const std::vector<tb::KitItem> temple = tb::TempleKit(/*withIdol*/ false);
				tb::PlaceKit(w, frame, temple, p.id + "_temple");
			}
			for (int k = 0; k < 5; ++k)
			{
				const double a = k * 2.0 * kPi / 5.0;
				const Vec2 q = c + Vec2{ std::cos(a), std::sin(a) } * 11.0;
				Piece(w, k % 2 ? "Obelisk_Ruined_2" : "Obelisk_Ruined_1", q, 0.0, YawFacing(c - q), 1.4, true);
				Piece(w, "CandleStick_Stand", c + Vec2{ std::cos(a + 0.6), std::sin(a + 0.6) } * 6.0, 0.0, 0.0, 1.0, false);
			}
			Piece(w, "Standing_Stone_1", c, 0.0, rng.Range(0.0, 360.0), 1.8, true);
			const double violet[3] = { 0.62, 0.38, 1.0 };
			Light(w, p.id + "_lueur", c, 2.5, 14.0, 2.0, violet);
			w.Occupy(c, 14.0);
		}

		/// Nid des vers : fosse d'os et de crânes, aiguilles rocheuses ; la ver-mère (182) et
		/// sa couvée (181) — rencontre forte de la région. Effet de bord : w.scatter, spawners.
		void BuildWormNest(World& w, const PoiDef& p)
		{
			Rng rng = PoiRng(w, p.id, 7351);
			const Vec2 c = p.center;
			for (int k = 0; k < 9; ++k)
			{
				const double a = k * 2.0 * kPi / 9.0 + rng.Range(-0.2, 0.2);
				Piece(w, k % 3 == 0 ? "Rock_Spire_2" : "Rock_Spire_1", c + Vec2{ std::cos(a), std::sin(a) } * rng.Range(18.0, 24.0), -0.5,
					rng.Range(0.0, 360.0), rng.Range(1.6, 2.6), true, rng.Range(0.0, 12.0));
			}
			for (int k = 0; k < 12; ++k)
			{
				const double a = rng.Range(0.0, 2.0 * kPi), d = rng.Range(2.0, 15.0);
				static const char* bones[] = { "Bones_Scatter_1", "Bones_Scatter_2", "Bones_Scatter_3" };
				Piece(w, bones[k % 3], c + Vec2{ std::cos(a), std::sin(a) } * d, 0.0, rng.Range(0.0, 360.0), rng.Range(1.0, 1.8), false);
			}
			for (int k = 0; k < 3; ++k)
				Piece(w, "Skull_Beast_1", c + Vec2{ rng.Range(-10.0, 10.0), rng.Range(-10.0, 10.0) }, 0.0, rng.Range(0.0, 360.0), rng.Range(1.6, 2.4), true);
			Piece(w, "Ground_Cracked_1", c, 0.02, rng.Range(0.0, 360.0), 4.0, false);
			Piece(w, "Treasure_Pile_1", c + Vec2{ 0.0, -6.0 }, 0.0, rng.Range(0.0, 360.0), 0.6, true);
			SpawnerDef mother;
			mother.id = "quete_" + p.id + "_ver_mere"; mother.archetypeId = 182; mother.position = c;
			mother.y = w.HeightAt(c) + 0.05; mother.count = 1; mother.respawnSec = 900; mother.leashM = 26.0;
			w.spawners.push_back(std::move(mother));
			for (int k = 0; k < 4; ++k)
				Spawn(w, p.id + "_couvee_" + std::to_string(k), 181, c + Vec2{ std::cos(k * kPi / 2.0), std::sin(k * kPi / 2.0) } * 12.0,
					2, 120, 18.0);
			w.Occupy(c, 26.0);
		}

		/// Belvédère (secret) : arche rocheuse qui encadre la Terre, banc, lanterne.
		void BuildBelvedere(World& w, const PoiDef& p)
		{
			Rng rng = PoiRng(w, p.id, 7361);
			const Vec2 c = p.center;
			Piece(w, "Rock_Arch_1", c, 0.0, rng.Range(0.0, 360.0), 2.2, true);
			Piece(w, "Bench", c + Vec2{ 0.0, 6.0 }, 0.0, 0.0, 1.0, true);
			Piece(w, "Lantern_Globe_1", c + Vec2{ 1.5, 6.0 }, 0.0, 0.0, 1.0, false);
			Piece(w, "Paper_Stack_1", c + Vec2{ -0.6, 6.0 }, 0.45, 0.0, 1.0, false); // carnet d'un guetteur
			w.Occupy(c, 10.0);
		}

		/// Salle (`salle`) : citernes de glace (nom « Citerne… ») ou mine de cristal (sinon) :
		/// entrée voûtée, amas de cristal, matériel. Effet de bord : w.scatter, lumières.
		void BuildLunarHall(World& w, const PoiDef& p)
		{
			Rng rng = PoiRng(w, p.id, 7371);
			const Vec2 c = p.center;
			const bool ice = p.name.find("Citerne") != std::string::npos;
			const double blue[3] = { 0.45, 0.75, 1.0 };
			Piece(w, "Dungeon_Vault_1", c, 0.0, rng.Range(0.0, 360.0), 1.2, true);
			if (ice) Piece(w, "Dungeon_Grate_1", c + Vec2{ 0.0, 5.0 }, 0.0, 0.0, 1.0, false);
			for (int k = 0; k < (ice ? 5 : 9); ++k)
			{
				const double a = rng.Range(0.0, 2.0 * kPi), d = rng.Range(6.0, 16.0);
				Piece(w, k % 2 ? "Oracle_Crystal_Cluster_2" : "Oracle_Crystal_Cluster_1", c + Vec2{ std::cos(a), std::sin(a) } * d, -0.3,
					rng.Range(0.0, 360.0), rng.Range(0.6, 1.2), true, rng.Range(0.0, 15.0));
			}
			if (!ice)
			{
				Piece(w, "Crane_Wood_1", c + Vec2{ 8.0, -4.0 }, 0.0, rng.Range(0.0, 360.0), 1.0, true);
				Piece(w, "Prop_Wagon", c + Vec2{ -7.0, 5.0 }, 0.0, rng.Range(0.0, 360.0), 1.0, true);
				Piece(w, "Torch_Pole_1", c + Vec2{ 3.0, 6.0 }, 0.0, 0.0, 1.0, true);
			}
			Light(w, p.id + "_cristal", c, 2.0, 14.0, ice ? 1.4 : 2.2, blue);
			w.Occupy(c, 18.0);
		}

		// ------------------------------------------------------------------ petits lieux

		/// Petits lieux lunaires sur un treillis GLOBAL de 300 m (un sur quatre sauté), loin des
		/// villes, des lieux, des pentes fortes : squelette de ver, éboulis d'aiguilles, caisses
		/// perdues, pierres de prière, petit impact, bivouac de patrouille. Décor seul.
		void BuildLunarMicro(World& w)
		{
			const double step = 300.0;
			const int gi0 = static_cast<int>(std::floor(w.terrainOriginX / step)) - 1;
			const int gj0 = static_cast<int>(std::floor(w.terrainOriginZ / step)) - 1;
			const int n = static_cast<int>(w.terrainSizeM / step) + 3;
			for (int jj = 0; jj < n; ++jj)
				for (int ii = 0; ii < n; ++ii)
				{
					const int i = gi0 + ii, j = gj0 + jj;
					const uint64_t h = Hash(w.master.seed, 7381, static_cast<uint64_t>(static_cast<int64_t>(i)),
						static_cast<uint64_t>(static_cast<int64_t>(j)));
					if (ToUnit(h) < 0.25) continue;
					const Vec2 c{ (i + 0.2 + 0.6 * ToUnit(Mix64(h + 1))) * step, (j + 0.2 + 0.6 * ToUnit(Mix64(h + 2))) * step };
					if (!w.OwnsPoint(c) || !w.InPlayableBounds(c, 80.0) || w.SlopeDegAt(c) > 18.0 || w.IsOccupied(c, 14.0)) continue;
					bool near = false;
					for (const CityDef& city : w.cities) near = near || std::hypot(c.x - city.center.x, c.z - city.center.z) < city.radiusM + 260.0;
					for (const PoiDef& poi : w.pois) near = near || std::hypot(c.x - poi.center.x, c.z - poi.center.z) < 140.0;
					if (near) continue;
					Rng rng(Mix64(h + 3));
					switch (rng.Below(6))
					{
					case 0: // squelette de ver : vertèbres alignées, crâne
					{
						const double a = rng.Range(0.0, 2.0 * kPi);
						const Vec2 d{ std::cos(a), std::sin(a) };
						for (int k = 0; k < 6; ++k)
							Piece(w, k % 2 ? "Bones_Scatter_1" : "Bones_Scatter_3", c + d * (k * 2.4), 0.0, YawAlong(d), 1.4, false);
						Piece(w, "Skull_Beast_1", c - d * 3.0, 0.0, YawFacing(d * -1.0), 1.6, true);
						break;
					}
					case 1: // éboulis d'aiguilles
						for (int k = 0; k < 4; ++k)
							Piece(w, k % 2 ? "Rock_Spire_1" : "Rock_Spire_3", c + Vec2{ rng.Range(-6.0, 6.0), rng.Range(-6.0, 6.0) }, -0.4,
								rng.Range(0.0, 360.0), rng.Range(0.8, 1.6), true, rng.Range(0.0, 25.0));
						break;
					case 2: // caisses perdues d'un convoi
						Piece(w, "Debris_Wheel_1", c, 0.0, rng.Range(0.0, 360.0), 1.0, false);
						for (int k = 0; k < 3; ++k)
							Piece(w, k % 2 ? "Barrel" : "Chest_Wood", c + Vec2{ rng.Range(-3.0, 3.0), rng.Range(-3.0, 3.0) }, 0.0,
								rng.Range(0.0, 360.0), 1.0, true, rng.Range(0.0, 30.0));
						break;
					case 3: // pierres de prière
						for (int k = 0; k < 3; ++k)
						{
							const double a = k * 2.0 * kPi / 3.0;
							Piece(w, "Standing_Stone_2", c + Vec2{ std::cos(a), std::sin(a) } * 3.0, 0.0, rng.Range(0.0, 360.0), 1.1, true);
						}
						Piece(w, "CandleStick_Stand", c, 0.0, 0.0, 1.0, false);
						break;
					case 4: // petit impact : sol fendu et cailloux
						Piece(w, "Ground_Cracked_1", c, 0.02, rng.Range(0.0, 360.0), 2.0, false);
						for (int k = 0; k < 5; ++k)
							Piece(w, "Pebble_Round_2", c + Vec2{ rng.Range(-5.0, 5.0), rng.Range(-5.0, 5.0) }, 0.0, rng.Range(0.0, 360.0),
								rng.Range(2.0, 3.5), false);
						break;
					default: // bivouac de patrouille
						Piece(w, "Tent_Pilgrim_1", c, 0.0, rng.Range(0.0, 360.0), 1.0, true);
						Piece(w, "Campfire_Spit_1", c + Vec2{ 3.5, 0.0 }, 0.0, rng.Range(0.0, 360.0), 1.0, true);
						Piece(w, "Banner_2_Cloth", c + Vec2{ -2.5, 2.0 }, 0.0, 0.0, 1.0, false);
						break;
					}
					w.Occupy(c, 8.0);
				}
		}
	}

	void BuildTowerArchPortal(World& w, PoiDef& p, Vec2 doorDir)
	{
		const Vec2 d = Unit(doorDir);
		const Vec2 c = p.center;
		// Arche (≈ 3,5 × 5,3 m) au centre du rez-de-chaussée (10 × 10 m), face à la porte.
		Piece(w, "Portal_Gothic_1", c, 0.02, YawAlong(Perp(d)), 0.55, false);
		TravelVortex(w, p, c, d, std::min(1.8, p.portalRadiusM));
		Light(w, p.id + "_arche", c, 3.2, 9.0, 3.0, kGreen);
		// Arrivée entre l'arche et la porte, hors du rayon de l'arche (mur intérieur à ≈ 4,4 m).
		p.hasArrival = true;
		p.arrival = c + d * std::min(3.8, p.portalRadiusM + 1.2);
	}

	void BuildLunarLandmarks(World& w)
	{
		if (!IsLunarMap(w.master)) return;
		for (PoiDef& p : w.pois)
		{
			if (!w.OwnsPoint(p.center)) continue;
			if (p.kind == "portail" && !p.link.empty()) BuildLunarArchTerrace(w, p);
			else if (p.kind == "palais_lunaire") BuildLunarPalace(w, p);
			else if (p.kind == "serre") BuildGreenhouses(w, p, p.secret);
			else if (p.kind == "caserne") BuildLegionCamp(w, p, p.name.find("Avant-poste") != std::string::npos);
			else if (p.kind == "obelisque") BuildObelisks(w, p);
			else if (p.kind == "nid_vers") BuildWormNest(w, p);
			else if (p.kind == "belvedere") BuildBelvedere(w, p);
			else if (p.kind == "salle") BuildLunarHall(w, p);
			else continue;
			++w.report.landmarks;
		}
		BuildLunarMicro(w);
	}
}
