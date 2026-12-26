// tools/world_gen — lieux bâtis (lot carte v1.0.132) : formes GÉNÉRÉES des POI de genre
// tour, chateau, phare, cascade et pont, à partir des pièces modulaires de meshes/props/
// (murs, arches, sols, toits de tour), posées en décor (scatter.bin).
//
// Les murs (Wall_*) ont une boîte de collision « mur » et les sols (Floor_*) un dessus
// marchable (game/data/collision/building_pieces.json) : on entre dans une tour par sa
// porte, on marche sur un pont. Toutes les formes sont déterministes (graine + id du POI).
// Un POI à l'état « ruine » (clé `state` du master) perd des pans de mur, ses étages hauts
// et son toit. Appelé par la génération de cellule après les agglomérations (WorldGen.cpp).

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

		/// Lacet (degrés) qui aligne l'axe X local d'un mesh sur la direction \p d (XZ).
		double YawAlong(Vec2 d) { return std::atan2(-d.z, d.x) * 57.29577951308232; }

		/// Pose une pièce de meshes/props/ à \p y mètres au-dessus du sol (heightmap finale).
		/// Une pièce solide de bâtiment (Wall_*, Floor_*, clôture) passe par le catalogue de
		/// collision (bit « pièce » : murs = barrières, sols = dessus marchable) ; les murs
		/// occultent la caméra ; arbres et rochers gardent la collision cylindrique.
		void Piece(World& w, const char* mesh, Vec2 p, double y, double yaw, double scale, bool solid)
		{
			ScatterDef s;
			s.mesh = std::string("meshes/props/") + mesh + ".gltf";
			s.position = p; s.yOffset = y; s.yawDeg = yaw; s.scale = scale;
			const std::string m(mesh);
			// Pièce du catalogue de collision (building_pieces.json) : murs, sols, barrières et,
			// atelier décors T2-T3, modules de pont et pont-levis (dessus marchable).
			const bool piece = m.rfind("Wall_", 0) == 0 || m.rfind("Floor_", 0) == 0 || m.rfind("Prop_WoodenFence", 0) == 0
				|| m.rfind("Bridge_", 0) == 0 || m.rfind("Boardwalk_", 0) == 0 || m.rfind("Drawbridge_", 0) == 0;
			s.flags = solid ? static_cast<uint8_t>(kSolid | (piece ? kPiece : 0u) | (m.rfind("Wall_", 0) == 0 ? kOccluder : 0u)) : 0u;
			s.cullClass = m.rfind("Wall_", 0) == 0 || m.rfind("Roof_", 0) == 0 ? 0 : 1; // bâti : grande distance de vue
			w.scatter.push_back(std::move(s));
		}

		/// Générateur pseudo-aléatoire déterministe propre à un POI.
		struct LandmarkRng
		{
			uint64_t s;
			double Next() { s = Mix64(s + 0x9E3779B97F4A7C15ull); return ToUnit(s); }
		};

		/// Tour (ronde si \p round, sinon carrée de côté 2·r) de \p levels étages de murs de pierre,
		/// porte au rez-de-chaussée vers \p doorDir, fenêtres aux étages, sol de dalles, toit conique
		/// (tour ronde intacte) ou créneaux. \p ruin : pans manquants (plus haut, plus de manques),
		/// pas de toit. \p baseY : altitude du pied au-dessus du sol (m).
		/// Effet de bord : w.scatter. Renvoie la hauteur du sommet (m au-dessus du pied).
		double BuildTower(World& w, Vec2 c, double r, int levels, bool round, Vec2 doorDir, bool ruin, LandmarkRng& rng, double baseY = 0.0, bool roof = true)
		{
			// Segments de 2 m (échelle s pour fermer exactement le pourtour).
			const double perim = round ? 2.0 * kPi * r : 8.0 * r;
			const int n = std::max(round ? 6 : 4, static_cast<int>(std::lround(perim / 2.0)) / (round ? 1 : 4) * (round ? 1 : 4));
			const double s = perim / n / 2.0;
			const double doorA = std::atan2(doorDir.z, doorDir.x);
			int doorK = 0;
			double best = 1e9;
			std::vector<Vec2> pos(static_cast<size_t>(n)), tan(static_cast<size_t>(n));
			for (int k = 0; k < n; ++k)
			{
				if (round)
				{
					const double a = (k + 0.5) * 2.0 * kPi / n;
					pos[k] = c + Vec2{ std::cos(a), std::sin(a) } * r;
					tan[k] = { -std::sin(a), std::cos(a) };
					const double da = std::fabs(std::remainder(a - doorA, 2.0 * kPi));
					if (da < best) { best = da; doorK = k; }
				}
				else
				{
					const int side = k / (n / 4), idx = k % (n / 4);
					static const Vec2 corner[4] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };
					static const Vec2 dir[4] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } };
					pos[k] = c + corner[side] * r + dir[side] * ((idx + 0.5) * 2.0 * s);
					tan[k] = dir[side];
					const Vec2 out = pos[k] - c;
					const double da = std::fabs(std::remainder(std::atan2(out.z, out.x) - doorA, 2.0 * kPi));
					if (da < best) { best = da; doorK = k; }
				}
			}
			const double h = kWallH * s;
			int top = levels;
			for (int lv = 0; lv < levels; ++lv)
			{
				const double ruinP = ruin ? Clamp(0.1 + 0.6 * lv / std::max(1, levels - 1), 0.0, 0.85) : 0.0;
				for (int k = 0; k < n; ++k)
				{
					if (ruin && lv > 0 && rng.Next() < ruinP) continue;
					const char* mesh = "Wall_UnevenBrick_Straight";
					if (lv == 0 && k == doorK) mesh = "Wall_UnevenBrick_Door_Round";
					else if (lv > 0 && k % 3 == 1) mesh = "Wall_UnevenBrick_Window_Thin_Round";
					Piece(w, mesh, pos[k], baseY + lv * h, YawAlong(tan[k]), s, true);
				}
				if (ruin && lv >= std::max(1, levels / 2) && rng.Next() < 0.5) { top = lv + 1; break; }
			}
			// Sol de dalles au rez-de-chaussée (dessus marchable).
			for (double x = -r + 1.0; x < r; x += 2.0)
				for (double z = -r + 1.0; z < r; z += 2.0)
					if (!round || x * x + z * z < (r - 0.6) * (r - 0.6))
						Piece(w, "Floor_Brick", c + Vec2{ x, z }, baseY + 0.02, 0.0, 1.0, true);
			const double topY = baseY + top * h;
			if (!ruin && roof && round)
				Piece(w, "Roof_Tower_RoundTiles", c, topY, 0.0, Clamp(r / 2.6, 0.6, 3.0), false);
			else if (!ruin)
				for (int k = 0; k < n; k += 2) // créneaux
					Piece(w, "Wall_UnevenBrick_Straight", pos[k], topY, YawAlong(tan[k]), 0.4 * s, true);
			// Éboulis au pied d'une ruine.
			if (ruin)
				for (int k = 0; k < 6; ++k)
				{
					const double a = rng.Next() * 2.0 * kPi, d = r + 1.0 + rng.Next() * 4.0;
					Piece(w, (k % 2) ? "Prop_Brick2" : "Rock_Medium_3", c + Vec2{ std::cos(a), std::sin(a) } * d, baseY, rng.Next() * 360.0, (k % 2) ? 1.6 : 0.7, false);
				}
			return top * h;
		}

		/// Mur droit de \p a à \p b (segments de 2 m mis à l'échelle), \p levels étages, créneaux
		/// au sommet ; \p gate : arche au milieu. Effet de bord : w.scatter.
		void BuildWall(World& w, Vec2 a, Vec2 b, int levels, bool ruin, bool gate, LandmarkRng& rng)
		{
			const double len = std::hypot(b.x - a.x, b.z - a.z);
			if (len < 1.0) return;
			const int n = std::max(1, static_cast<int>(std::lround(len / 2.0)));
			const double s = len / n / 2.0;
			const Vec2 d = (b - a) * (1.0 / len);
			for (int k = 0; k < n; ++k)
			{
				const Vec2 p = a + d * ((k + 0.5) * 2.0 * s);
				const bool mid = gate && k == n / 2;
				for (int lv = 0; lv < levels; ++lv)
				{
					if (ruin && rng.Next() < 0.25 + 0.3 * lv) continue;
					const char* mesh = (mid && lv == 0) ? "Wall_Arch" : "Wall_UnevenBrick_Straight";
					Piece(w, mesh, p, lv * kWallH * s, YawAlong(d), s, !(mid && lv == 0));
				}
				if (!ruin && k % 2 == 0) Piece(w, "Wall_UnevenBrick_Straight", p, levels * kWallH * s, YawAlong(d), 0.4 * s, true);
			}
		}

		/// Château : enceinte circulaire (rayon 26 m × échelle) à créneaux et porte en arche vers
		/// \p gateDir, 4 tours d'angle, donjon rond central, corps de logis accolé au donjon, arbres
		/// dans la cour ; douves sèches creusées autour (château intact). Ruine : pans manquants,
		/// sans toits ni arbres. Effet de bord : w.scatter, w.height (douves).
		void BuildCastle(World& w, Vec2 c, double sc, Vec2 gateDir, bool ruin, LandmarkRng& rng)
		{
			const double R = 26.0 * sc;
			const int segs = std::max(12, static_cast<int>(std::lround(2.0 * kPi * R / 8.0)));
			const double gateA = std::atan2(gateDir.z, gateDir.x);
			int gateK = 0; double best = 1e9;
			for (int k = 0; k < segs; ++k)
			{
				const double a = (k + 0.5) * 2.0 * kPi / segs;
				const double da = std::fabs(std::remainder(a - gateA, 2.0 * kPi));
				if (da < best) { best = da; gateK = k; }
			}
			for (int k = 0; k < segs; ++k)
			{
				const double a0 = k * 2.0 * kPi / segs, a1 = (k + 1) * 2.0 * kPi / segs;
				BuildWall(w, c + Vec2{ std::cos(a0), std::sin(a0) } * R, c + Vec2{ std::cos(a1), std::sin(a1) } * R, 2, ruin, k == gateK, rng);
			}
			// Tours d'angle.
			for (int t = 0; t < 4; ++t)
			{
				const double a = gateA + kPi / 4.0 + t * kPi / 2.0;
				BuildTower(w, c + Vec2{ std::cos(a), std::sin(a) } * R, 3.5 * sc, 3, true, Vec2{ -std::cos(a), -std::sin(a) }, ruin, rng);
			}
			// Donjon et corps de logis (rectangle accolé au donjon, côté opposé à la porte).
			const Vec2 back{ -std::cos(gateA), -std::sin(gateA) };
			const Vec2 keep = c + back * (6.0 * sc);
			BuildTower(w, keep, 5.0 * sc, ruin ? 4 : 5, true, Vec2{ std::cos(gateA), std::sin(gateA) }, ruin, rng);
			const Vec2 side{ -back.z, back.x };
			const Vec2 lc = keep + side * (10.0 * sc);
			const double hw = 6.0 * sc, hd = 3.5 * sc;
			const Vec2 q0 = lc - side * hw - back * hd, q1 = lc + side * hw - back * hd, q2 = lc + side * hw + back * hd, q3 = lc - side * hw + back * hd;
			BuildWall(w, q0, q1, 2, ruin, true, rng); BuildWall(w, q1, q2, 2, ruin, false, rng);
			BuildWall(w, q2, q3, 2, ruin, false, rng); BuildWall(w, q3, q0, 2, ruin, false, rng);
			if (!ruin)
			{
				Piece(w, "Roof_RoundTiles_8x12", lc, 2.0 * kWallH, YawAlong(back), sc, false);
				for (int k = 0; k < 3; ++k) // arbres de la cour
				{
					const double a = gateA + (k - 1) * 0.7;
					Piece(w, "CommonTree_2", c + Vec2{ std::cos(a), std::sin(a) } * (14.0 * sc), 0.0, rng.Next() * 360.0, 0.9 + 0.3 * rng.Next(), true);
				}
				// Pont-levis abaissé devant la porte (atelier décors T3, pl.42), charnière au pied
				// de l'arche, tablier vers l'extérieur (+Z local).
				Piece(w, "Drawbridge_1", c + gateDir * (R + 0.4), 0.05, std::atan2(gateDir.x, gateDir.z) * 180.0 / kPi, 1.0, true);
				// Douves sèches : anneau creusé de 3 m entre 1,2 R et 1,4 R (pont-levis = porte).
				const double r0 = R * 1.15, r1 = R * 1.4;
				for (int j = 0; j < w.height.height; ++j)
				{
					const double z = w.height.WorldZ(j);
					if (std::fabs(z - c.z) > r1 + 4.0) continue;
					for (int i = 0; i < w.height.width; ++i)
					{
						const double x = w.height.WorldX(i);
						const double d = std::hypot(x - c.x, z - c.z);
						if (d < r0 || d > r1) continue;
						const double ang = std::fabs(std::remainder(std::atan2(z - c.z, x - c.x) - gateA, 2.0 * kPi));
						if (ang * d < 4.0) continue; // passage devant la porte
						const double t = std::sin((d - r0) / (r1 - r0) * kPi);
						w.height.At(i, j) -= 3.0 * t;
					}
				}
			}
		}

		/// Cascade : trois vasques en gradins (lacs à surface plate, 4 m plus bas chacune) le long
		/// de \p dir, chaque terrasse aplanie à sa vasque, rochers aux chutes. Effet de bord :
		/// w.lakes, w.height, w.scatter.
		void BuildCascade(World& w, const PoiDef& p, Vec2 dir, LandmarkRng& rng)
		{
			const double y0 = w.HeightAt(p.center) + 6.0;
			const double radii[3] = { 9.0, 7.5, 6.5 };
			for (int k = 0; k < 3; ++k)
			{
				const Vec2 c = p.center + dir * (k * 17.0 - 17.0);
				const double water = y0 - 4.0 * k;
				const double r = radii[k];
				// Terrasse : le sol suit la vasque (berge 0,4 m au-dessus de l'eau, fond 1,4 m dessous).
				for (int j = std::max(0, w.height.IndexZ(c.z - r - 10)); j <= std::min(w.height.height - 1, w.height.IndexZ(c.z + r + 10)); ++j)
					for (int i = std::max(0, w.height.IndexX(c.x - r - 10)); i <= std::min(w.height.width - 1, w.height.IndexX(c.x + r + 10)); ++i)
					{
						const double d = std::hypot(w.height.WorldX(i) - c.x, w.height.WorldZ(j) - c.z);
						double& h = w.height.At(i, j);
						if (d < r) h = water - 1.4 * (1.0 - d / r) - 0.2;
						else if (d < r + 10.0) h = Lerp(water + 0.4, h, SmoothStep(r, r + 10.0, d));
					}
				Lake l;
				l.name = p.id + "_vasque_" + std::to_string(k);
				l.center = c; l.radiusM = r; l.waterY = water;
				for (int q = 0; q < 16; ++q) // contour CCW (water.bin), bord légèrement irrégulier
				{
					const double a = q * 2.0 * kPi / 16.0, rr = r * (0.92 + 0.08 * rng.Next());
					l.polygon.push_back(c + Vec2{ std::cos(a), std::sin(a) } * rr);
				}
				w.lakes.push_back(l);
				// Rochers à la chute (entre deux vasques) et autour.
				for (int q = 0; q < 5; ++q)
				{
					const Vec2 side{ -dir.z, dir.x };
					const Vec2 rp = c + dir * (r + 1.5) + side * ((q - 2) * 2.4);
					// Gros rochers moussus au pied des chutes (atelier décors T3, pl.10).
					Piece(w, (q % 2) ? "Rock_Mossy_2" : "Rock_Mossy_3", rp, water - 0.5 - 1.5 * rng.Next(), rng.Next() * 360.0, 0.8 + 0.4 * rng.Next(), true);
				}
			}
			w.Occupy(p.center, 40.0);
		}

		/// Pont isolé (lieu « Pont … ») : ravine creusée sous le pont (6 m de creux, 30 m de long)
		/// et pont de pierre à arches, ou de bois (\p wood), le long de \p dir. Ruine : tablier
		/// coupé au milieu. Effet de bord : w.height, w.scatter, occupation.
		void BuildBridgeLandmark(World& w, const PoiDef& p, Vec2 dir, bool wood, bool ruin, LandmarkRng& rng)
		{
			const bool rope = wood && p.name.find("corde") != std::string::npos;
			const Vec2 nrm{ -dir.z, dir.x };
			const double deck = w.HeightAt(p.center);
			// Ravine perpendiculaire au pont.
			for (int j = std::max(0, w.height.IndexZ(p.center.z - 22)); j <= std::min(w.height.height - 1, w.height.IndexZ(p.center.z + 22)); ++j)
				for (int i = std::max(0, w.height.IndexX(p.center.x - 22)); i <= std::min(w.height.width - 1, w.height.IndexX(p.center.x + 22)); ++i)
				{
					const Vec2 q{ w.height.WorldX(i) - p.center.x, w.height.WorldZ(j) - p.center.z };
					const double along = q.x * dir.x + q.z * dir.z, across = q.x * nrm.x + q.z * nrm.z;
					if (std::fabs(across) > 16.0) continue;
					const double t = SmoothStep(7.0, 2.0, std::fabs(along)) * SmoothStep(16.0, 10.0, std::fabs(across));
					w.height.At(i, j) -= 6.0 * t;
				}
			const int along = 8; // 16 m de tablier
			for (int u = 0; u < along; ++u)
			{
				if (ruin && (u == 3 || u == 4)) continue; // tablier effondré au milieu
				const Vec2 c = p.center + dir * ((u + 0.5 - along * 0.5) * 2.0);
				const double ground = w.HeightAt(c);
				// Atelier décors T2 (n° 81-83) : modules de pont — cordes et planches (n° 82),
				// passerelle de bois (n° 83) ou tablier et parapets de pierre (n° 81).
				if (rope)
				{
					Piece(w, "Bridge_Rope_Deck_1", c, deck - ground, YawAlong(dir), 1.0, true);
					continue;
				}
				for (int v = 0; v < 2; ++v)
					Piece(w, wood ? "Boardwalk_Deck_1" : "Bridge_Stone_Deck_1", c + nrm * ((v - 0.5) * 2.0), deck - ground, YawAlong(dir), 1.0, true);
				for (int side = -1; side <= 1; side += 2)
				{
					if (ruin && rng.Next() < 0.4) continue;
					const Vec2 e = c + nrm * (side * 2.2);
					if (wood) Piece(w, "Prop_WoodenFence_Single", e, deck - w.HeightAt(e), YawAlong(dir), 1.0, true);
					else Piece(w, "Bridge_Stone_Parapet_1", e, deck - w.HeightAt(e), YawAlong(dir), 1.0, true);
				}
			}
			if (!wood)
				for (int side = -1; side <= 1; side += 2)
					for (int u = 0; u < 3; ++u)
					{
						if (ruin && u == 1) continue;
						const Vec2 a = p.center + dir * ((u - 1) * 4.6) + nrm * (side * 2.05);
						Piece(w, "Bridge_Stone_Arch_1", a, deck - 6.6 - 0.35 - w.HeightAt(a), YawAlong(dir), 2.2, false);
					}
			w.Occupy(p.center, 18.0);
		}
	}

	// ---------------------------------------------------------------------------------
	// v1.0.140 — PALAIS IMPÉRIAL (POI de genre « palais », Lhynn) sur la plateforme du
	// sommet d'une acropole. Monument signature RÉINTERPRÉTÉ (LORE_BD §16.66) : façade
	// gothique dédiée (Palace_Imperial_Facade_1 : porte centrale traversante, statues
	// colossales à sujet neutre), corps du palais et enceinte en pièces modulaires, quatre
	// flèches (Palace_Imperial_Spire_1), parvis à braseros et cyprès, salle du trône
	// (tapis, trône, braseros), jardin à l'arrière (fontaine, haies, statues, cyprès).
	// v1.0.145 : la salle du trône devient une longue NEF de 72 × 26 m couverte (BD-T1 p.28),
	// porte à vantaux sculptés, statues colossales, trône sur une pyramide à degrés.
	// ---------------------------------------------------------------------------------
	namespace
	{
		/// Pose un monument dédié du palais (meshes/props/<mesh>.gltf) : solide, collision par
		/// le catalogue de pièces (game/data/collision/building_pieces.json : boîtes orientées),
		/// occulteur caméra, grande distance de vue. \p frontDir : direction (unitaire, XZ) vers
		/// laquelle le côté +Z local du mesh est tourné ; \p scale : échelle uniforme (la collision
		/// du catalogue suit la matrice monde). Effet de bord : w.scatter.
		void PalaceMonument(World& w, const char* mesh, Vec2 p, Vec2 frontDir, double scale)
		{
			ScatterDef s;
			s.mesh = std::string("meshes/props/") + mesh + ".gltf";
			s.position = p;
			s.yawDeg = std::atan2(frontDir.x, frontDir.z) * 180.0 / kPi;
			s.scale = scale;
			s.flags = static_cast<uint8_t>(kSolid | kPiece | kOccluder);
			s.cullClass = 0;
			w.scatter.push_back(std::move(s));
		}

		/// Construit le palais impérial centré sur \p c (centre de la plateforme). \p u :
		/// direction unitaire vers l'escalier (porte, façade) ; \p topR : rayon de la
		/// plateforme (m, 70 m pour Lhynn depuis v1.0.145 : la nef de 72 m, la façade, le parvis
		/// et le jardin y tiennent). Repère local : u (avant), v (gauche). Effet de bord :
		/// w.scatter, w.pointLights, occupation de w.
		void BuildImperialPalace(World& w, const PoiDef& p, Vec2 c, Vec2 u, double topR, LandmarkRng& rng)
		{
			const Vec2 v{ -u.z, u.x };
			auto at = [&](double du, double dv) { return c + u * du + v * dv; };
			const double yawU = std::atan2(u.x, u.z) * 180.0 / kPi; // +Z local vers u
			// Enceinte octogonale (2 étages de murs), ouverte de 10 m vers l'escalier entre deux
			// tours ; tours rondes à trois angles arrière.
			const double Re = topR - 3.0;
			const double au = std::atan2(u.z, u.x);
			std::vector<Vec2> corner(8);
			for (int k = 0; k < 8; ++k)
			{
				const double a = au + kPi / 8.0 + k * kPi / 4.0;
				corner[static_cast<size_t>(k)] = c + Vec2{ std::cos(a), std::sin(a) } * Re;
			}
			for (int k = 0; k < 8; ++k)
			{
				const Vec2 a = corner[static_cast<size_t>((k + 7) % 8)], b = corner[static_cast<size_t>(k)];
				if (k == 0)
				{
					// Côté de l'escalier : deux pans et un passage de 10 m au milieu.
					const Vec2 mid = (a + b) * 0.5, d = (b - a) * (1.0 / std::hypot(b.x - a.x, b.z - a.z));
					BuildWall(w, a, mid - d * 5.0, 2, false, false, rng);
					BuildWall(w, mid + d * 5.0, b, 2, false, false, rng);
					for (int sg = -1; sg <= 1; sg += 2)
						BuildTower(w, mid + d * (sg * 7.6), 2.6, 4, true, u, false, rng);
				}
				else
					BuildWall(w, a, b, 2, false, false, rng);
			}
			for (int k = 2; k <= 6; k += 2)
				BuildTower(w, corner[static_cast<size_t>(k)], 2.6, 4, true, Vec2{ 0.0, 0.0 } - u, false, rng);
			// Retour du propriétaire (25/11/2026 : « le palais n'est pas assez volumineux ») :
			// monuments dédiés à l'échelle kScale (façade ≈ 65 × 49 m, flèches ≈ 62 m).
			const double kScale = 1.3;
			auto yawTo = [](Vec2 d) { return std::atan2(d.x, d.z) * 180.0 / kPi; }; // +Z local vers d
			// Pièce du catalogue de collision (boîtes orientées de building_pieces.json), grande
			// distance de vue ; \p occluder : fondu d'occlusion caméra.
			auto catalogPiece = [&](const char* mesh, Vec2 q, double y, double yaw, double scale, bool occluder) {
				ScatterDef sd;
				sd.mesh = std::string("meshes/props/") + mesh + ".gltf";
				sd.position = q; sd.yOffset = y; sd.yawDeg = yaw; sd.scale = scale;
				sd.flags = static_cast<uint8_t>(kSolid | kPiece | (occluder ? kOccluder : 0u));
				sd.cullClass = 0;
				w.scatter.push_back(std::move(sd));
			};
			auto light = [&](const std::string& id, Vec2 q, double y, double radius, double intensity) {
				PointLightDef L;
				L.id = p.id + "_" + id; L.position = q; L.y = w.HeightAt(q) + y;
				L.radiusM = radius; L.intensity = intensity; L.r = 1.0; L.g = 0.62; L.b = 0.3;
				w.pointLights.push_back(L);
			};
			// v1.0.145 (demande du propriétaire du 27/11/2026, BD-T1 p.28 cases 1, 2, 6 et 8 ;
			// BD-T3 p.24 case 7) — SALLE DU TRÔNE en longue NEF : 72 × 26 m, murs de 9 étages
			// (≈ 28 m) à hautes baies, toiture d'ardoise à voûte brisée (Palace_Hall_Roof_1),
			// entrée par la porte monumentale à vantaux sculptés (Door_Throne_Imperial_1) juste
			// derrière la haute baie de la façade, deux rangées de statues colossales
			// encapuchonnées (Statue_Hall_Hooded_1), rosace au-dessus du trône, trône au sommet
			// d'une pyramide à degrés (Throne_Dais_Imperial_1) couverte du tapis rouge. La
			// plateforme de l'acropole passe de 56 à 70 m de rayon (arbitrage Q4 b, master).
			// Repère : la nef va de hallFront (porte) à hallBack (fond, côté mer).
			const double hallHalf = 13.0;
			const double hallFront = std::min(34.0, topR - 36.0);
			const double hallBack = hallFront - 72.0;
			const int hallLevels = 9;
			const double hallH = hallLevels * kWallH;
			// Façade dédiée : son parement arrière (Z local −2 m × 1,3) contre le mur avant de la nef.
			PalaceMonument(w, "Palace_Imperial_Facade_1", at(hallFront + 3.0, 0.0), u, kScale);
			// Murs de la nef : modules de 2 m, hautes baies (fenêtres en lancette) aux étages 5 à 7
			// une travée sur trois ; mur avant ouvert sur la porte (10,4 m), mur du fond plein.
			auto naveWall = [&](Vec2 a, Vec2 b, bool windows) {
				const double len = std::hypot(b.x - a.x, b.z - a.z);
				const int n = std::max(1, static_cast<int>(std::lround(len / 2.0)));
				const double sc = len / n / 2.0;
				const Vec2 d = (b - a) * (1.0 / len);
				for (int k = 0; k < n; ++k)
				{
					const Vec2 q = a + d * ((k + 0.5) * 2.0 * sc);
					for (int lv = 0; lv < hallLevels; ++lv)
					{
						const bool win = windows && lv >= 5 && lv <= 7 && k % 3 == 1;
						Piece(w, win ? "Wall_UnevenBrick_Window_Thin_Round" : "Wall_UnevenBrick_Straight", q, lv * kWallH * sc, YawAlong(d), sc, true);
					}
				}
			};
			for (int sg = -1; sg <= 1; sg += 2)
			{
				naveWall(at(hallBack, sg * hallHalf), at(hallFront, sg * hallHalf), true);
				naveWall(at(hallFront, sg * hallHalf), at(hallFront, sg * 5.6), false);
			}
			naveWall(at(hallBack, -hallHalf), at(hallBack, hallHalf), false);
			// Mur au-dessus de la porte : de son linteau (18,2 m) au haut des murs, 6 modules.
			{
				const int nLin = 6;
				const double scL = 2.0 * 5.6 / nLin / 2.0;
				for (int k = 0; k < nLin; ++k)
					for (double y = 18.2; y < hallH - 0.1; y += kWallH * scL)
						Piece(w, "Wall_UnevenBrick_Straight", at(hallFront, -5.6 + (k + 0.5) * 2.0 * scL), y, YawAlong(v), scL, true);
			}
			// Porte de la salle du trône (vantaux ouverts vers l'intérieur) : le plan du cadre est
			// à +1,8 m du pivot du mesh (Z local), aligné sur le mur avant.
			catalogPiece("Door_Throne_Imperial_1", at(hallFront - 1.8, 0.0), 0.0, yawTo(u), 1.0, false);
			// Sol de dalles de la nef.
			for (double du = hallBack + 1.0; du < hallFront; du += 2.0)
				for (double dv = -hallHalf + 1.0; dv < hallHalf; dv += 2.0)
					Piece(w, "Floor_Brick", at(du, dv), 0.02, yawU, 1.0, true);
			// Toiture (voûte brisée vue de l'intérieur), posée sur le haut des murs ; pas de collision.
			{
				ScatterDef roof;
				roof.mesh = "meshes/props/Palace_Hall_Roof_1.gltf";
				roof.position = at(0.5 * (hallFront + hallBack), 0.0);
				roof.yOffset = hallH;
				roof.yawDeg = yawTo(u);
				roof.cullClass = 0;
				w.scatter.push_back(std::move(roof));
			}
			// Estrade pyramidale et trône au fond ; rosace au-dessus (mur du fond).
			const double daisU = hallBack + 9.0;
			catalogPiece("Throne_Dais_Imperial_1", at(daisU, 0.0), 0.0, yawU, 1.0, false);
			Piece(w, "Throne_Wood_1", at(daisU - 0.6, 0.0), 3.92, yawU, 1.6, true);
			Piece(w, "Window_Rose_1", at(hallBack + 0.4, 0.0), 15.0, YawAlong(v), 2.6, false);
			// Tapis rouge de la porte au pied de l'estrade (3 m de large).
			for (double du = hallFront - 9.0; du > daisU + 7.0 + 4.0; du -= 18.0)
				Piece(w, "Carpet_Runner_1", at(du, 0.0), 0.04, yawU, 1.5, false);
			Piece(w, "Carpet_Runner_1", at(daisU + 7.0 + 9.0, 0.0), 0.05, yawU, 1.5, false);
			// Statues colossales le long des murs, tournées vers l'axe ; braseros entre elles.
			int nStat = 0;
			for (double du = hallFront - 10.0; du > daisU + 9.0; du -= 12.0)
				for (int sg = -1; sg <= 1; sg += 2)
				{
					catalogPiece("Statue_Hall_Hooded_1", at(du, sg * (hallHalf - 2.8)), 0.0, yawTo(v * static_cast<double>(-sg)), 1.0, false);
					const Vec2 b = at(du - 6.0, sg * (hallHalf - 3.2));
					Piece(w, "Brazier_Column_1", b, 0.0, 0.0, 1.2, true);
					if (sg > 0 && nStat % 2 == 0) light("nef_" + std::to_string(nStat), b, 2.8, 16.0, 2.0);
					if (sg > 0) ++nStat;
				}
			for (int sg = -1; sg <= 1; sg += 2)
			{
				const Vec2 b = at(daisU + 2.0, sg * 9.0);
				Piece(w, "Brazier_Column_1", b, 0.0, 0.0, 1.5, true);
				light(std::string("trone_") + (sg > 0 ? "1" : "0"), b, 3.4, 18.0, 2.4);
			}
			// Flèches : deux aux angles du fond, deux au droit du milieu de la nef (hors des murs).
			for (int sg = -1; sg <= 1; sg += 2)
			{
				PalaceMonument(w, "Palace_Imperial_Spire_1", at(hallBack - 4.0, sg * (hallHalf + 6.0)), u, kScale);
				PalaceMonument(w, "Palace_Imperial_Spire_1", at(0.5 * (hallFront + hallBack), sg * (hallHalf + 6.0)), u, kScale);
			}
			// Parvis : braseros allumés, cyprès en pots, statues à sujet neutre (entre la façade
			// et le bord de la plateforme, où part l'escalier).
			const double parvis = hallFront + 15.0;
			for (int k = 0; k < 2; ++k)
				for (int sg = -1; sg <= 1; sg += 2)
				{
					const Vec2 b = at(parvis + 3.0 + 9.0 * k, sg * 7.0);
					Piece(w, "Brazier_Column_1", b, 0.0, 0.0, 1.4, true);
					light("brasero_" + std::to_string(k * 2 + (sg > 0 ? 1 : 0)), b, 3.2, 14.0, 2.2);
				}
			for (double du = parvis + 1.0; du <= topR - 6.0; du += 4.0)
				for (int sg = -1; sg <= 1; sg += 2)
					Piece(w, "Tree_Cypress_Potted_1", at(du, sg * 15.0), 0.0, rng.Next() * 360.0, 1.0, true);
			for (int sg = -1; sg <= 1; sg += 2)
				Piece(w, "Statue_Garden_1", at(parvis + 7.0, sg * 22.0), 0.0, yawU + (sg > 0 ? -90.0 : 90.0), 1.0, true);
			// Jardin à l'arrière (T4 pl.7), entre le fond de la nef et l'enceinte : fontaine, haies
			// taillées, cyprès, statues.
			const double garden = hallBack - 14.0;
			if (garden - 6.0 < -(topR - 4.0)) { w.Occupy(c, topR); return; } // plateforme trop petite
			Piece(w, "Fountain_Basin_1", at(garden, 0.0), 0.0, rng.Next() * 45.0, 1.2, true);
			for (int k = 0; k < 8; ++k)
			{
				const double a = k * kPi / 4.0;
				Piece(w, "Hedge_Trimmed_1", at(garden + 5.0 * std::cos(a), 5.0 * std::sin(a)), 0.0, 0.0, 1.0, true);
			}
			for (int sg = -1; sg <= 1; sg += 2)
			{
				for (int k = 0; k < 3; ++k)
					Piece(w, k % 2 ? "Tree_Cypress_2" : "Tree_Cypress_1", at(hallBack - 6.0 - 6.0 * k, sg * 10.0), 0.0, rng.Next() * 360.0, 0.8, true);
				Piece(w, "Statue_Garden_2", at(garden, sg * 8.5), 0.0, yawU + (sg > 0 ? -90.0 : 90.0), 1.0, true);
			}
			w.Occupy(c, topR);
		}

		/// v1.0.143 — PALAIS DU MAGISTER (Magistrya, BD-T2 p.20, 23, 25 ; LORE_BD §16.69), au
		/// sommet de la ville-tour (POI de genre « palais » sur la plateforme d'un pic). Repère :
		/// \p u vers l'arrivée de la rampe (portail), \p v à gauche. Construit : parapet de la
		/// plateforme (ouvert sur la rampe), quatre tours rondes aux angles ; SALLE DU TRÔNE en
		/// longueur (46 × 18 m, murs de 6 étages, sol de dalles), portail gothique à rosace sans
		/// pentagramme (Portal_Gothic_1, Window_Rose_1), deux rangées de colonnes torsadées
		/// colossales (Column_Twisted_Giant_1, ≈ 16 m), tapis, braseros, trône sur estrade et
		/// fauteuil sculpté ; LABORATOIRE au fond (porte de bois en plein cintre, charpente, table
		/// de pierre, étagères d'apothicaire, alambic, chaudron, chaînes à crochet). Signatures de
		/// la BD (pentagramme marqué « H », machine d'extraction) non reproduites. v1.0.148 :
		/// PLONGEOIR de pierre en saillie hors du parapet, à l'opposé du portail (derrière le
		/// laboratoire ; exploit secret, LORE_BD §16.74). Effet de bord : w.scatter,
		/// w.pointLights, occupation de w.
		void BuildMagisterPalace(World& w, const PoiDef& p, Vec2 c, Vec2 u, double topR, LandmarkRng& rng)
		{
			const Vec2 v{ -u.z, u.x };
			auto at = [&](double du, double dv) { return c + u * du + v * dv; };
			const double yawU = std::atan2(u.x, u.z) * 180.0 / kPi; // +Z local vers u
			auto light = [&](const std::string& id, Vec2 q, double y, double radius, double intensity) {
				PointLightDef L;
				L.id = p.id + "_" + id; L.position = q; L.y = w.HeightAt(q) + y;
				L.radiusM = radius; L.intensity = intensity; L.r = 1.0; L.g = 0.62; L.b = 0.3;
				w.pointLights.push_back(L);
			};
			// Parapet de la plateforme, ouvert de 14 m sur l'arrivée de la rampe.
			const double rimR = topR - 0.5;
			const int nRim = static_cast<int>(std::lround(2.0 * kPi * rimR / 2.0));
			const double au = std::atan2(u.z, u.x);
			for (int k = 0; k < nRim; ++k)
			{
				const double a = (k + 0.5) * 2.0 * kPi / nRim;
				if (std::fabs(std::remainder(a - au, 2.0 * kPi)) * rimR < 7.0) continue;
				// v1.0.148 : ouverture du plongeoir (derrière le laboratoire, côté lac).
				if (std::fabs(std::remainder(a - TowerBoardRad(au), 2.0 * kPi)) * rimR < kTowerBoardGapHalfM + 1.0) continue;
				const Vec2 dir{ std::cos(a), std::sin(a) };
				Piece(w, "Bridge_Stone_Parapet_1", c + dir * rimR, 0.0, YawAlong(Vec2{ -dir.z, dir.x }), 1.0, true);
			}
			// v1.0.148 — PLONGEOIR (décision du propriétaire du 06/12/2026, exploit « Six Cents
			// Mètres de Foi ») : dalle de pierre en saillie de kTowerBoardLengthM hors du parapet,
			// à l'opposé du portail ; deux braseros à sa racine (on la voit du lac, de nuit). Sans
			// garde-fou : on s'y élance en courant. Le shard reconnaît un saut parti d'ici et fini
			// dans le lac (world/<monde>/jump_challenges.json, Settlements.cpp).
			{
				const Vec2 bd{ std::cos(TowerBoardRad(au)), std::sin(TowerBoardRad(au)) };
				const Vec2 bs{ -bd.z, bd.x };
				for (double r = rimR + 1.0; r <= rimR + kTowerBoardLengthM - 1.0 + 1e-6; r += 2.0)
					Piece(w, "Bridge_Stone_Deck_1", c + bd * r, -0.01, YawAlong(bs), 1.0, true);
				for (int sg = -1; sg <= 1; sg += 2)
				{
					const Vec2 b = c + bd * (rimR - 1.2) + bs * (sg * 2.6);
					Piece(w, "Brazier_Column_1", b, 0.0, 0.0, 1.0, true);
					light("plongeoir_" + std::to_string(sg > 0 ? 1 : 0), b, 2.4, 10.0, 1.6);
				}
			}
			// Tours rondes aux angles (« des tours dans les angles », p.20).
			for (int k = 0; k < 4; ++k)
			{
				const double a = au + kPi / 4.0 + k * kPi / 2.0;
				const Vec2 dir{ std::cos(a), std::sin(a) };
				BuildTower(w, c + dir * (topR - 4.5), 2.8, 7, true, dir * -1.0, false, rng);
			}
			// Salle du trône : murs (6 étages ≈ 18,7 m), passage au portail, arche vers le laboratoire.
			// Dimensions proportionnées à la plateforme (rayon 32 m : salle de 34 × 16 m).
			const double hallFront = 0.6 * topR, hallBack = -0.45 * topR, hallHalf = 8.0;
			for (int sg = -1; sg <= 1; sg += 2)
			{
				BuildWall(w, at(hallBack, sg * hallHalf), at(hallFront, sg * hallHalf), 6, false, false, rng);
				BuildWall(w, at(hallFront, sg * hallHalf), at(hallFront, sg * 4.0), 6, false, false, rng);
			}
			BuildWall(w, at(hallBack, -hallHalf), at(hallBack, hallHalf), 6, false, true, rng);
			for (double du = hallBack + 1.0; du < hallFront; du += 2.0)
				for (double dv = -hallHalf + 1.0; dv < hallHalf; dv += 2.0)
					Piece(w, "Floor_Brick", at(du, dv), 0.02, yawU, 1.0, true);
			// Portail gothique (rosace sans pentagramme) et rosace au-dessus.
			Piece(w, "Portal_Gothic_1", at(hallFront + 0.5, 0.0), 0.0, YawAlong(v), 1.25, false);
			Piece(w, "Window_Rose_1", at(hallFront + 0.4, 0.0), 13.2, YawAlong(v), 1.2, false);
			for (int sg = -1; sg <= 1; sg += 2)
			{
				const Vec2 b = at(hallFront + 4.0, sg * 6.0);
				Piece(w, "Brazier_Column_1", b, 0.0, 0.0, 1.4, true);
				light("parvis_" + std::to_string(sg > 0 ? 1 : 0), b, 3.2, 14.0, 2.0);
			}
			// Colonnes torsadées colossales (deux rangées), tapis, braseros.
			// (collision par le catalogue de pièces : socle, fût, chapiteau ; grande distance de vue)
			for (int k = 0; k < 4; ++k)
				for (int sg = -1; sg <= 1; sg += 2)
				{
					ScatterDef col;
					col.mesh = "meshes/props/Column_Twisted_Giant_1.gltf";
					col.position = at(hallFront - 4.0 - 7.0 * k, sg * 4.8);
					col.yawDeg = rng.Next() * 360.0;
					col.flags = static_cast<uint8_t>(kSolid | kPiece);
					col.cullClass = 0;
					w.scatter.push_back(std::move(col));
				}
			for (int k = 0; k < 2; ++k)
				Piece(w, "Carpet_Runner_1", at(hallFront - 7.0 - 12.0 * k, 0.0), 0.06, yawU, 1.0, false);
			for (int k = 0; k < 3; ++k)
				for (int sg = -1; sg <= 1; sg += 2)
				{
					const Vec2 b = at(hallFront - 7.5 - 7.0 * k, sg * 2.6);
					Piece(w, "Brazier_Column_1", b, 0.0, 0.0, 1.0, true);
					if (sg > 0) light("salle_" + std::to_string(k), b, 2.4, 12.0, 1.8);
				}
			// Estrade (dalles relevées), trône face au portail, fauteuil sculpté à côté.
			for (double du = hallBack + 2.0; du <= hallBack + 6.0; du += 2.0)
				for (double dv = -3.0; dv <= 3.0; dv += 2.0)
					Piece(w, "Bridge_Stone_Deck_1", at(du, dv), 0.36, yawU, 1.0, true);
			Piece(w, "Throne_Wood_1", at(hallBack + 3.0, 0.0), 0.37, yawU, 1.5, true);
			Piece(w, "Armchair_Carved_1", at(hallBack + 3.4, 2.2), 0.37, yawU, 1.0, true);
			// Laboratoire (p.23, p.25) : murs de 3 étages, sol de dalles, porte de bois en plein
			// cintre ouverte dans l'arche, charpente, mobilier d'alchimiste.
			const double labBack = -0.84 * topR, labHalf = 7.0;
			for (int sg = -1; sg <= 1; sg += 2)
				BuildWall(w, at(labBack, sg * labHalf), at(hallBack, sg * labHalf), 3, false, false, rng);
			BuildWall(w, at(labBack, -labHalf), at(labBack, labHalf), 3, false, false, rng);
			for (double du = labBack + 1.0; du < hallBack; du += 2.0)
				for (double dv = -labHalf + 1.0; dv < labHalf; dv += 2.0)
					Piece(w, "Floor_Brick", at(du, dv), 0.02, yawU, 1.0, true);
			Piece(w, "Door_2_Round", at(hallBack - 0.4, -1.2), 0.0, yawU + 70.0, 1.0, false);
			const double labMid = 0.5 * (labBack + hallBack);
			for (int k = 0; k < 3; ++k)
			{
				const double du = hallBack - 2.5 - 3.6 * k;
				Piece(w, "Beam_Truss_1", at(du, 0.0), 6.2, YawAlong(v), 1.75, false);
				Piece(w, "Chain_Hook_1", at(du, -2.5 + 2.5 * k), 3.0, 0.0, 1.0, false);
			}
			Piece(w, "Table_Stone_1", at(labMid, 0.0), 0.0, YawAlong(u), 1.2, true);
			Piece(w, "Alembic_1", at(labMid, 0.5), 1.08, 0.0, 1.0, false);
			Piece(w, "Book_5", at(labMid - 0.2, -0.6), 1.09, 30.0, 1.0, false);
			Piece(w, "Cauldron", at(labBack + 2.0, 4.0), 0.0, 0.0, 1.2, true);
			for (int k = 0; k < 2; ++k)
				for (int sg = -1; sg <= 1; sg += 2)
					Piece(w, "Shelf_Apothecary_1", at(hallBack - 3.0 - 4.0 * k, sg * (labHalf - 0.6)), 0.0, YawAlong(u) + (sg > 0 ? 180.0 : 0.0), 1.0, true);
			Piece(w, "Shelf_Small_Bottles", at(labBack + 0.6, 2.0), 0.0, yawU, 1.0, false);
			light("laboratoire", at(labMid, 0.0), 4.0, 12.0, 1.5);
			// 10/12/2026 — kit d'ambiance « laboratoire » de la boîte à outils (docs/world/
			// BOITE_A_OUTILS.md §9), posé EN PLUS du mobilier ci-dessus : athanor, soufflet et cuve
			// au fond, creuset, mortier et séchoir le long des murs (entre les étagères), table
			// d'alchimie, lutrin et caisse de part et d'autre de la table de pierre. Plan vide si
			// la pièce fait moins de 10 m de profondeur.
			{
				namespace tb = tools::world_gen::toolbox;
				tb::KitFrame frame;
				frame.origin = at(labBack, 0.0); frame.into = u; frame.right = v;
				const std::vector<tb::KitItem> lab = tb::LaboratoryKit(2.0 * labHalf, hallBack - labBack);
				tb::PlaceKit(w, frame, lab, p.id + "_laboratoire");
			}
			w.Occupy(c, topR);
		}
	}

	// ---------------------------------------------------------------------------------
	// v1.0.144 — FEYHIN LOKCTHAT (BD-T2 p.7-12) : arène des gladiateurs et ses geôles
	// creusées sous les gradins (POI de genre « arene »), cathédrale au sommet de la ville
	// perchée (POI de genre « cathedrale », plateforme d'une acropole). Éléments génériques
	// réinterprétés (LORE_BD §16.70) : aucun blason, aucun monument signature.
	// ---------------------------------------------------------------------------------
	namespace
	{
		constexpr double kArenaPisteR = 22.0;   ///< rayon de la piste (m, échelle 1), palissade au bord
		constexpr double kArenaStandsR = kArenaStandsROuterM;  ///< rayon extérieur des gradins (mur à arcades)
		constexpr double kCellFloorDepth = 4.6; ///< sol des geôles sous la piste (m) : voûte de 4,4 m
		constexpr double kSectorDeg = 15.0;     ///< secteur d'un module de gradins (24 modules)
		constexpr double kRingPivotR = 29.75;   ///< pivot des modules d'anneau (decor_props.py ARENA_PIV)

		/// Pose une pièce à l'altitude ABSOLUE \p y (m) : yOffset = y - sol à la position (le
		/// client pose l'instance sur sa heightmap). \p flags : bits kSolid / kPiece / kOccluder.
		/// \p yaw : lacet (degrés) ; \p cull : classe de distance de vue (0 = bâti, loin).
		void PieceAbs(World& w, const char* mesh, Vec2 p, double y, double yaw, double scale, uint8_t flags, uint8_t cull = 0)
		{
			ScatterDef s;
			s.mesh = std::string("meshes/props/") + mesh + ".gltf";
			s.position = p; s.yOffset = y - w.HeightAt(p); s.yawDeg = yaw; s.scale = scale;
			s.flags = flags; s.cullClass = cull;
			w.scatter.push_back(std::move(s));
		}

		/// Applique \p fn(i, j, d) à chaque échantillon de la heightmap (et de la carte urbaine,
		/// même grille) à moins de \p r mètres de \p c ; d = distance au centre (m).
		template <typename F>
		void ForEachSample(World& w, Vec2 c, double r, F&& fn)
		{
			const int i0 = std::max(0, w.height.IndexX(c.x - r)), i1 = std::min(w.height.width - 1, w.height.IndexX(c.x + r));
			const int j0 = std::max(0, w.height.IndexZ(c.z - r)), j1 = std::min(w.height.height - 1, w.height.IndexZ(c.z + r));
			for (int j = j0; j <= j1; ++j)
				for (int i = i0; i <= i1; ++i)
				{
					const double d = std::hypot(w.height.WorldX(i) - c.x, w.height.WorldZ(j) - c.z);
					if (d <= r) fn(i, j, d);
				}
		}

		/// Lacet (degrés) qui tourne le +Z local d'un mesh (glTF) vers \p d (XZ) : convention des
		/// monuments (PalaceMonument) ; côté Blender, le mesh regarde vers −Y.
		double YawFront(Vec2 d) { return std::atan2(d.x, d.z) * 180.0 / kPi; }

		/// Lumière ponctuelle de flamme (brasero, torche) à l'altitude absolue \p y.
		void Flame(World& w, const std::string& id, Vec2 p, double y, double radius, double intensity)
		{
			PointLightDef L;
			L.id = id; L.position = p; L.y = y;
			L.radiusM = radius; L.intensity = intensity; L.r = 1.0; L.g = 0.6; L.b = 0.25;
			w.pointLights.push_back(L);
		}

		/// Arène de gladiateurs (BD-T2 p.9-10) centrée sur \p A, entrée tournée vers \p u
		/// (unitaire : vers la route), geôles dans l'axe \p g (unitaire, ≠ u : revers ou flanc le
		/// plus loin de l'eau, choisi par l'appelant). \p sc : échelle du POI.
		///  - piste de terre battue (rayon 22 m), palissade de planches et poteaux à braseros ;
		///  - 24 modules de gradins de 15° (Arena_Stands_1 : neuf rangs, mur à arcades), dont le
		///    module d'entrée (Arena_Gate_1 : piliers de gros blocs, passage de 6 m) ;
		///  - geôles (BD-T2 p.12, arbitrage Q5 du propriétaire : vrai sous-sol creusé puis couvert,
		///    sans masque de trous) : fosse creusée sous les gradins du revers, galerie de trois
		///    travées voûtées (Dungeon_Vault_1) et cachot du fond, portes à barreaux, torches et
		///    chaînes ; descente à ciel ouvert depuis l'extérieur (rampe à 0,5, murs de soutènement),
		///    dalles marchables au niveau du sol sur le reste de la fosse ; zone d'ambiance sombre.
		/// Effet de bord : w.height (fosse, rampe), w.urban (piste), w.scatter, w.pointLights,
		/// w.ambianceZones, occupation de w.
		void BuildArena(World& w, const PoiDef& p, Vec2 A, Vec2 u, Vec2 g, LandmarkRng& rng)
		{
			const double sc = p.scale;
			const Vec2 v{ -u.z, u.x };
			const Vec2 gn{ -g.z, g.x };
			const double y0 = w.HeightAt(A);            // niveau de la piste
			const double floorY = y0 - kCellFloorDepth * sc;
			auto atG = [&](double radial, double across) { return A + g * (radial * sc) + gn * (across * sc); };

			// --- 1. Fosse des geôles et rampe (AVANT toute pose : les yOffset suivent le sol final).
			// Échantillons creusés : radial 28..58 m, de part et d'autre ±13 m dans l'axe des geôles ;
			// toute la zone utile (cachot dès 33 m, ±2,4 m) est à plus d'un pas de heightmap (4,9 m)
			// d'un échantillon non creusé : sol plat sous les voûtes. Au-delà de 45 m : rampe à 0,5.
			const double rampStart = 45.0, slope = 0.5;
			// Rayon d'emprise : tout le dispositif (dalles comprises, radial 62 m) tient dans
			// ArenaFootprintM (64 m x échelle), réservé dans la ville avant les maisons (marge 4 m).
			ForEachSample(w, A, 70.0 * sc, [&](int i, int j, double) {
				{
					const Vec2 q{ w.height.WorldX(i) - A.x, w.height.WorldZ(j) - A.z };
					const double radial = (q.x * g.x + q.z * g.z) / sc, across = std::fabs(q.x * gn.x + q.z * gn.z) / sc;
					if (radial < 28.0 || radial > 58.0 || across > 13.0) return;
					const double depth = radial <= rampStart ? kCellFloorDepth : std::max(0.0, kCellFloorDepth - (radial - rampStart) * slope);
					w.height.At(i, j) = std::min(w.height.At(i, j), y0 - depth * sc);
				}
			});

			// --- 2. Piste : terre battue, plate, dégagée.
			ForEachSample(w, A, kArenaStandsR * sc + 2.0, [&](int i, int j, double d) {
				if (d <= kArenaPisteR * sc) w.urban.At(i, j) = 2;
				else if (w.urban.At(i, j) == 0) w.urban.At(i, j) = 1;
			});
			w.Occupy(A, ArenaFootprintM(p));

			// --- 3. Gradins (24 secteurs) : entrée au secteur 0 (vers u), fondations (jupes de
			// pierre jusqu'à −5 m) sur les secteurs au-dessus de la fosse (axe g ± 2 secteurs).
			const double a0 = std::atan2(u.z, u.x);
			const double ag = std::atan2(g.z, g.x);
			const uint8_t kMon = static_cast<uint8_t>(kSolid | kPiece | kOccluder);
			for (int k = 0; k < 24; ++k)
			{
				const double a = a0 + k * kSectorDeg * kPi / 180.0;
				const Vec2 dir{ std::cos(a), std::sin(a) };
				const Vec2 mp = A + dir * (kRingPivotR * sc);
				PieceAbs(w, k == 0 ? "Arena_Gate_1" : "Arena_Stands_1", mp, y0, YawFront(dir), sc, kMon);
				if (std::fabs(std::remainder(a - ag, 2.0 * kPi)) < 38.0 * kPi / 180.0)
					PieceAbs(w, "Arena_Foundation_1", mp, y0 - 5.2 * sc, YawFront(dir), sc, 0u);
			}
			// Poteaux à braseros au bord de la piste (tous les 30°, hors de l'entrée), un sur deux allumé (FEY-25).
			for (int k = 1; k < 12; ++k)
			{
				const double a = a0 + (k * 30.0) * kPi / 180.0;
				const Vec2 dir{ std::cos(a), std::sin(a) };
				const Vec2 pp = A + dir * ((kArenaPisteR - 0.6) * sc);
				PieceAbs(w, "Arena_Post_Brazier_1", pp, y0, YawFront(dir), sc, kSolid, 1);
				if (k % 2 == 0) Flame(w, p.id + "_brasero_" + std::to_string(k), pp, y0 + 4.9 * sc, 16.0, 2.4);
			}
			// Playtest FEY-20 (25/12/2026) : `/tp arène` devant l'entrée (avant : repère commun avec la
			// cathédrale, entre les deux monuments).
			w.poiArrivals[p.id] = { A + u * ((kArenaStandsR + 7.0) * sc) };
			// Playtest FEY-25 (25/12/2026, arène « sans vie ») : couronne de mâts à fanions et de
			// bannières unies au sommet du mur (12,5 m), entre les modules (T2 p.9-10, éléments
			// génériques, aucun blason).
			for (int k = 0; k < 24; ++k)
			{
				const double a = a0 + (k + 0.5) * kSectorDeg * kPi / 180.0;
				const Vec2 dir{ std::cos(a), std::sin(a) };
				const char* mast = k % 2 == 0 ? "Pennant_Pole_1" : (k % 4 == 1 ? "Banner_Standing_1" : "Banner_Standing_2");
				PieceAbs(w, mast, A + dir * ((kArenaStandsR - 0.7) * sc), y0 + 12.4 * sc, YawFront(dir * -1.0), 1.5, 0u, 0);
			}
			// Enseigne du service « arene » devant l'entrée (pictogramme, Sign_Service_arene).
			{
				const Vec2 sp = A + u * ((kArenaStandsR + 4.0) * sc) + v * (6.0 * sc);
				PieceAbs(w, "Sign_Service_arene", sp, w.HeightAt(sp), YawFront(u), 1.0, kSolid, 1);
				for (int sg = -1; sg <= 1; sg += 2)
				{
					const Vec2 tp = A + u * ((kArenaStandsR + 1.5) * sc) + v * (sg * 5.0 * sc);
					PieceAbs(w, "Brazier_Column_1", tp, w.HeightAt(tp), 0.0, 1.0, kSolid, 1);
					Flame(w, p.id + "_entree_" + std::to_string(sg > 0 ? 1 : 0), tp, w.HeightAt(tp) + 2.0, 12.0, 2.0);
				}
			}

			// --- 4. Geôles : galerie de trois travées voûtées (radial 33 à 45 m) et cachot du fond.
			const double yawG = YawFront(g);
			const uint8_t kVault = static_cast<uint8_t>(kSolid | kPiece);
			for (int t = 0; t < 3; ++t)
				PieceAbs(w, "Dungeon_Vault_1", atG(35.0 + 4.0 * t, 0.0), floorY, yawG, sc, kVault);
			// Fond du cachot (radial 33 m) : mur plein, porte à barreaux devant (cellule fermée).
			for (int sg = -1; sg <= 1; sg += 2)
				PieceAbs(w, "Wall_UnevenBrick_Straight", atG(33.1, sg * 1.0), floorY, YawAlong(gn), sc, kVault);
			PieceAbs(w, "Dungeon_Grate_1", atG(33.4, 0.0), floorY, YawFront(g), sc, 0u, 1);
			// Portes de cellules contre les murs de la galerie, torches entre elles, chaînes au cachot.
			for (int t = 0; t < 3; ++t)
				for (int sg = -1; sg <= 1; sg += 2)
				{
					const Vec2 wallN = gn * static_cast<double>(-sg); // vers l'axe de la galerie
					if (t < 2) PieceAbs(w, "Dungeon_Grate_1", atG(35.0 + 4.0 * t, sg * 1.95), floorY, YawFront(wallN), sc, 0u, 1);
					const Vec2 tp = atG(37.0 + 4.0 * t, sg * 1.95);
					PieceAbs(w, "Torch_Metal", tp, floorY + 1.9 * sc, YawFront(wallN), sc, 0u, 1);
					if (t != 1) Flame(w, p.id + "_geole_" + std::to_string(t) + (sg > 0 ? "d" : "g"), tp + wallN * 0.4, floorY + 2.2 * sc, 7.0, 1.6);
				}
			// Chaînes pendues à la voûte du cachot (Chain_Hook_1 : 3,2 m, sommet sous la clé de voûte).
			for (int sg = -1; sg <= 1; sg += 2)
				PieceAbs(w, "Chain_Hook_1", atG(34.4, sg * 1.2), floorY + 0.8 * sc, YawFront(gn * static_cast<double>(-sg)), sc, 0u, 1);
			PieceAbs(w, "Chain_Coil", atG(34.6, 0.8), floorY, rng.Next() * 360.0, sc, 0u, 1);
			PieceAbs(w, "Bucket_Wooden_1", atG(36.2, -1.3), floorY, rng.Next() * 360.0, sc, 0u, 1);
			// Tête de galerie (radial 45 m) : mur de soutènement autour de la voûte, du sol des geôles
			// à 1,6 m au-dessus du sol extérieur (garde-corps) ; linteau au-dessus du passage de 4 m ;
			// deux torches de part et d'autre de l'entrée.
			for (double ac = -5.0; ac <= 5.01; ac += 2.0)
			{
				if (std::fabs(ac) < 2.5) continue;
				for (int lv = 0; lv < 2; ++lv)
					PieceAbs(w, "Wall_UnevenBrick_Straight", atG(45.2, ac), floorY + lv * kWallH * sc, YawAlong(gn), sc, kVault);
			}
			for (double ac : { -1.77, -0.59, 0.59, 1.77 })
				PieceAbs(w, "Wall_UnevenBrick_Straight", atG(45.2, ac), floorY + 4.4 * sc, YawAlong(gn), 0.59 * sc, kVault);
			for (int sg = -1; sg <= 1; sg += 2)
			{
				const Vec2 tp = atG(45.6, sg * 2.6);
				PieceAbs(w, "Torch_Metal", tp, floorY + 2.4 * sc, YawFront(g * -1.0), sc, 0u, 1);
				Flame(w, p.id + "_descente_" + std::to_string(sg > 0 ? 1 : 0), tp, floorY + 2.7 * sc, 8.0, 1.6);
			}
			// Descente : murs de soutènement de part et d'autre (±3 m), en gradins sur la rampe,
			// jusqu'au-dessus du sol extérieur ; garde-corps d'un mur bas au sommet.
			for (double r = rampStart + 1.0; r < rampStart + kCellFloorDepth / slope + 1.0; r += 2.0)
			{
				const double base = floorY + std::max(0.0, (r - 1.0 - rampStart) * slope) * sc;
				for (int sg = -1; sg <= 1; sg += 2)
					for (double yy = base; yy < y0 + 0.9 * sc; yy += kWallH * sc)
						PieceAbs(w, "Wall_UnevenBrick_Straight", atG(r, sg * 3.2), yy, YawAlong(g), sc, kVault);
			}
			// Dalles au niveau du sol sur la fosse hors des gradins et hors de la descente, jusqu'aux
			// premiers échantillons non creusés (fosse + un pas de heightmap : aucun creux visible).
			for (double r = 38.0; r <= 62.0; r += 2.0)
				for (double ac = -19.0; ac <= 19.01; ac += 2.0)
				{
					const Vec2 q = atG(r, ac);
					if (std::hypot(q.x - A.x, q.z - A.z) < (kArenaStandsR - 0.5) * sc) continue;   // sous les gradins
					if (r >= rampStart - 0.5 && std::fabs(ac) < 2.5) continue;                       // descente
					PieceAbs(w, "Floor_UnevenBrick", q, y0 + 0.02, YawAlong(g), sc, static_cast<uint8_t>(kSolid | kPiece), 1);
				}
			// Zone d'ambiance sombre (geôles) : sous le niveau de la piste seulement.
			AmbianceZoneDef az;
			az.id = p.id + "_geoles"; az.label = p.name;
			az.center = atG(39.0, 0.0); az.radiusM = 10.0 * sc;
			az.floorY = floorY - 0.5; az.topY = y0 - 0.5; az.darkness = 0.75;
			w.ambianceZones.push_back(az);
		}

		/// Playtest FEY-08 (21/12/2026, vue d'arrivée de Feyhin Lokcthat dans la BD : la rivière
		/// s'étale en lac sous le pont, un îlot rocheux y émerge) — îlot de chaque élargissement
		/// marqué `islet` : dans l'axe du lit, en aval du pont (le pont est au centre de
		/// l'élargissement) à 30 % de sa longueur, décalé d'un sixième de sa largeur ; butte de
		/// 9 m de rayon émergeant de 1,8 m (heightmap), couronne de rochers à demi immergés, bloc
		/// moussu et un arbre au sommet. Décor seul (aucune collision de sol ajoutée). Effet de
		/// bord : w.height, w.scatter, occupation de w.
		void BuildRiverIslets(World& w)
		{
			for (const RiverCourseDef& rc : w.master.riverCourses)
				for (const RiverCourseDef::Widening& wd : rc.widenings)
				{
					if (!wd.islet) continue;
					// Axe local du lit (points de la cellule les plus proches du centre).
					const River* best = nullptr;
					size_t kb = 0;
					double db = 1e18;
					for (const River& rv : w.rivers)
						for (size_t k = 0; k < rv.points.size(); ++k)
						{
							const double d = std::hypot(rv.points[k].x - wd.center.x, rv.points[k].z - wd.center.z);
							if (d < db) { db = d; best = &rv; kb = k; }
						}
					if (!best || db > wd.widthM || best->points.size() < 3) continue;
					const size_t k0 = kb > 0 ? kb - 1 : kb, k1 = std::min(best->points.size() - 1, kb + 1);
					Vec2 along = best->points[k1] - best->points[k0];
					const double al = std::hypot(along.x, along.z);
					if (al < 1e-6) continue;
					along = along * (1.0 / al);
					const Vec2 side{ -along.z, along.x };
					// Aval : sens de parcours des points (la surface décroît le long du cours).
					const Vec2 c = wd.center + along * (0.30 * wd.lengthM) + side * (wd.widthM / 6.0);
					if (!w.OwnsPoint(c)) continue;
					size_t kc = 0;
					double dc = 1e18;
					for (size_t k = 0; k < best->points.size(); ++k)
					{
						const double d = std::hypot(best->points[k].x - c.x, best->points[k].z - c.z);
						if (d < dc) { dc = d; kc = k; }
					}
					const double water = best->waterY[kc];
					const double rIs = 9.0, rFoot = 16.0;
					ForEachSample(w, c, rFoot, [&](int i, int j, double d) {
						const double top = water + 1.8 - 0.6 * (d / rIs) * (d / rIs);
						const double y = d <= rIs ? top : Lerp(water + 1.2, w.height.At(i, j), SmoothStep(rIs, rFoot, d));
						w.height.At(i, j) = std::max(w.height.At(i, j), y);
					});
					LandmarkRng rng{ Hash(w.master.seed, HashString(rc.id.c_str()), 2112) };
					static const char* rocks[] = { "Rock_Water_1", "Rock_Water_2", "Rock_Water_3" };
					for (int k = 0; k < 9; ++k)
					{
						const double a = (k + 0.3 * rng.Next()) * 2.0 * kPi / 9.0;
						const double r = rIs * (0.75 + 0.35 * rng.Next());
						const Vec2 q = c + Vec2{ std::cos(a), std::sin(a) } * r;
						PieceAbs(w, rocks[k % 3], q, water - 0.8, rng.Next() * 360.0, 2.4 + 1.2 * rng.Next(), kSolid, 1);
					}
					PieceAbs(w, "Boulder_Moss_1", c + side * 2.5, w.HeightAt(c + side * 2.5) - 0.4, rng.Next() * 360.0, 2.2, kSolid, 1);
					PieceAbs(w, "Rock_Medium_2", c - along * 3.0, w.HeightAt(c - along * 3.0) - 0.3, rng.Next() * 360.0, 1.8, kSolid, 1);
					PieceAbs(w, "Tree_Oak_Lone_1", c - side * 1.5, w.HeightAt(c - side * 1.5) - 0.2, rng.Next() * 360.0, 0.7, kSolid, 1);
					w.Occupy(c, rFoot);
				}
		}

		/// Playtest NPK-01 (21/12/2026, décision du propriétaire ; BD : île aux neuf pics noirs
		/// dans un lac, monolithe des Grands Vents au centre, pont à arches) — MONT DES NEUF PICS
		/// (relief `neuf_pics` du master), sculpté dans sa cellule après l'eau :
		///  - île en dôme doux (1,2 m au bord, 5,2 m au centre au-dessus de l'eau), grève au bord ;
		///  - neuf pics : butte rocheuse de 24 m de rayon portant une aiguille Rock_Spire (de 55 %
		///    à 100 % de height_m, le plus haut à l'opposé du pont) et deux aiguilles secondaires,
		///    sur un arc qui laisse libre le secteur du pont (±26°) ; pins au pied de chaque pic ;
		///  - clairière centrale : grand menhir (monolithe des Grands Vents) et cercle de pierres ;
		///  - pont de pierre à arches (tablier de 6 m à 4,5 m au-dessus de l'eau, piles, parapets,
		///    rampes aux deux bouts) de l'île à la rive dans la direction `bridge_deg` ;
		///  - rochers à demi immergés et petites aiguilles dans l'eau autour de l'île.
		/// Effet de bord : w.height, w.scatter, w.pointLights, occupation de w.
		void BuildNeufPics(World& w)
		{
			for (const ReliefDef& r : w.master.reliefs)
			{
				if (r.type != "neuf_pics" || !w.OwnsPoint(r.center)) continue;
				const Lake* lake = nullptr;
				for (const Lake& l : w.lakes) if (l.name == "lac_" + r.id) lake = &l;
				if (!lake) { w.Warn("neuf pics " + r.id + " : lac absent"); continue; }
				const double water = lake->waterY, R = r.topRadiusM;
				const Vec2 o = r.center, bdir = r.dir, bside{ -r.dir.z, r.dir.x };
				LandmarkRng rng{ Hash(w.master.seed, HashString(r.id.c_str()), 909) };
				auto inBridge = [&](Vec2 q, double half) {
					const Vec2 d = q - o;
					return d.x * bdir.x + d.z * bdir.z > 0.0 && std::fabs(d.x * bside.x + d.z * bside.z) < half;
				};
				// --- 1. Île : dôme doux, grève au bord, raccord au lit du lac.
				ForEachSample(w, o, R + 12.0, [&](int i, int j, double d) {
					double& h = w.height.At(i, j);
					if (d <= R)
					{
						const double dome = water + 1.2 + 4.0 * (1.0 - SmoothStep(0.0, 0.85 * R, d));
						h = Lerp(dome, water + 0.3, SmoothStep(0.9 * R, R, d));
					}
					else h = std::max(h, Lerp(water + 0.3, h, SmoothStep(R, R + 12.0, d)));
				});
				// --- 2. Neuf pics sur un arc de 308° (le secteur du pont, ±26°, reste libre).
				// Playtest NPK-02 (22/12/2026, « les pics du cercle extérieur ne sont pas assez gros »,
				// aiguilles noires de la BD) : chaque pic est un massif de basalte (aiguille principale
				// Rock_Spire_Basalt_3 à la hauteur du pic, trois aiguilles secondaires serrées autour) sur
				// un socle plus haut et plus large (34 m, +26 m).
				const double a0 = std::atan2(bdir.z, bdir.x) + 26.0 * kPi / 180.0;
				struct Peak { Vec2 p; double h; };
				std::vector<Peak> peaks;
				for (int k = 0; k < 9; ++k)
				{
					const double a = a0 + k * (308.0 / 8.0) * kPi / 180.0 + (rng.Next() - 0.5) * 0.06;
					const double rr = R * (0.52 + 0.20 * rng.Next());
					const double hk = k == 4 ? r.heightM : r.heightM * (0.6 + 0.33 * rng.Next());
					peaks.push_back({ o + Vec2{ std::cos(a), std::sin(a) } * rr, hk });
				}
				constexpr double kPeakFootM = 34.0, kPeakRiseM = 26.0;
				for (const Peak& pk : peaks)
				{
					ForEachSample(w, pk.p, kPeakFootM, [&](int i, int j, double d) {
						const double k = 1.0 - d / kPeakFootM;
						w.height.At(i, j) += kPeakRiseM * std::pow(std::max(0.0, k), 1.1);
					});
				}
				int spires = 0;
				constexpr double kBasaltMainH = 43.8, kBasaltSideH = 42.3; // Rock_Spire_Basalt_3 / _2 à l'échelle 1
				for (const Peak& pk : peaks)
				{
					// Playtest NPK-05 (25/12/2026, pics « posés en surplomb » : base large visible au-dessus
					// de la pente) : l'aiguille descend jusqu'au sol le plus bas de son pourtour. Deux
					// passes : son échelle (donc son pourtour) dépend de sa base.
					auto lowestUnder = [&](Vec2 at, double radius) {
						double lo = w.HeightAt(at);
						for (int q = 0; q < 16; ++q)
						{
							const double a = q * 2.0 * kPi / 16.0;
							lo = std::min(lo, w.HeightAt(at + Vec2{ std::cos(a), std::sin(a) } * radius));
						}
						return lo - 1.0;
					};
					double base = w.HeightAt(pk.p) - 2.0;
					double mainScale = std::max(0.8, (pk.h - (base - water)) / kBasaltMainH);
					for (int pass = 0; pass < 2; ++pass)
					{
						base = std::max(lowestUnder(pk.p, 7.5 * mainScale), water - 3.0);
						mainScale = std::max(0.8, (pk.h - (base - water)) / kBasaltMainH);
					}
					PieceAbs(w, "Rock_Spire_Basalt_3", pk.p, base, rng.Next() * 360.0, mainScale, kSolid, 0);
					++spires;
					for (int s2 = 0; s2 < 3; ++s2)
					{
						const double a = (s2 + rng.Next() * 0.6) * 2.0 * kPi / 3.0;
						const Vec2 q = pk.p + Vec2{ std::cos(a), std::sin(a) } * (0.16 * mainScale * 14.0 + 3.0 * rng.Next());
						const double sideH = (pk.h - (base - water)) * (0.45 + 0.25 * rng.Next());
						const double sideScale = std::max(0.6, sideH / kBasaltSideH);
						PieceAbs(w, "Rock_Spire_Basalt_2", q, std::max(lowestUnder(q, 5.5 * sideScale), water - 3.0), rng.Next() * 360.0, sideScale, kSolid, 0);
						++spires;
					}
					w.Occupy(pk.p, 26.0);
				}
				// Pins au pied des pics (hors pic central, pont, escalier et grève).
				static const char* pines[] = { "Pine_1", "Pine_2", "Pine_3", "Pine_4", "Pine_5" };
				for (const Peak& pk : peaks)
					for (int t = 0; t < 16; ++t)
					{
						const double a = rng.Next() * 2.0 * kPi;
						const Vec2 q = pk.p + Vec2{ std::cos(a), std::sin(a) } * (30.0 + 16.0 * rng.Next());
						const double dq = std::hypot(q.x - o.x, q.z - o.z);
						if (dq < kNeufPicsFootRadiusM + 6.0 || dq > R - 10.0 || inBridge(q, kNeufPicsStairHalfWidthM + 6.0) || w.IsOccupied(q, 3.0)) continue;
						PieceAbs(w, pines[t % 5], q, w.HeightAt(q) - 0.2, rng.Next() * 360.0, 0.8 + 0.4 * rng.Next(), kSolid, 1);
						w.Occupy(q, 2.5);
					}
				// --- 3. Pic central (NPK-03, 22/12/2026, « celui central est trop petit… il doit y avoir
				// des escaliers pour aller sur l'autel qui est tout en haut ») : butte de basalte dont
				// le sommet plat porte le monolithe des Grands Vents, l'autel et le cercle de pierres ;
				// escalier taillé dans la butte vers le pont (rampe marchable de la heightmap, volées
				// Stairs_Street_1 en décor, comme l'escalier de rue de Feyhin).
				const double gy = w.HeightAt(o);
				const double topY = gy + kNeufPicsAltarRiseM;
				ForEachSample(w, o, kNeufPicsFootRadiusM, [&](int i, int j, double d) {
					double& h = w.height.At(i, j);
					const double t = Clamp((d - kNeufPicsTopRadiusM) / (kNeufPicsFootRadiusM - kNeufPicsTopRadiusM), 0.0, 1.0);
					h = std::max(h, topY - kNeufPicsAltarRiseM * std::pow(t, 0.75));
				});
				// Rampe : niveau du sommet au bord du plateau, puis −0,6 m par mètre jusqu'au sol de
				// l'île ; entaille à flancs raides dans la butte, remblai adouci au-delà.
				double stairFoot = kNeufPicsTopRadiusM;
				while (stairFoot < R - 20.0 && topY - (stairFoot - kNeufPicsTopRadiusM) * kNeufPicsStairSlope > w.HeightAt(o + bdir * stairFoot) + 0.2)
					stairFoot += 1.0;
				auto rampY = [&](double along) { return topY - std::max(0.0, along - kNeufPicsTopRadiusM) * kNeufPicsStairSlope; };
				ForEachSample(w, o, stairFoot + 12.0, [&](int i, int j, double) {
					const Vec2 q{ w.height.WorldX(i), w.height.WorldZ(j) };
					const Vec2 d = q - o;
					const double along = d.x * bdir.x + d.z * bdir.z, lat = std::fabs(d.x * bside.x + d.z * bside.z);
					if (along < kNeufPicsTopRadiusM - 2.0 || along > stairFoot + 4.0 || lat > 2.0 * kNeufPicsStairHalfWidthM) return;
					double& h = w.height.At(i, j);
					const double ry = rampY(along);
					if (lat <= kNeufPicsStairHalfWidthM) h = ry;
					else if (ry > h) h = Lerp(ry, h, SmoothStep(kNeufPicsStairHalfWidthM, 2.0 * kNeufPicsStairHalfWidthM, lat));
				});
				const Vec2 climb = bdir * -1.0;
				const int flights = static_cast<int>(std::floor((stairFoot - kNeufPicsTopRadiusM) / 3.0));
				for (int k = 0; k < flights; ++k)
				{
					const Vec2 p = o + bdir * (kNeufPicsTopRadiusM + 3.0 * k + 1.5);
					const double baseY = topY - 1.8 * (k + 1);
					for (int q = -1; q <= 1; ++q)
					{
						const Vec2 sp = p + bside * (q * 2.5);
						PieceAbs(w, "Stairs_Street_1", sp, baseY, toolbox::YawFacing(climb), 1.0, 0u, 0);
					}
				}
				for (double along = kNeufPicsTopRadiusM - 2.0; along <= stairFoot + 2.0; along += 2.0)
					w.Occupy(o + bdir * along, kNeufPicsStairHalfWidthM + 1.0);
				// Flancs : aiguilles de basalte au pied de la butte (sous le sommet), hors escalier.
				for (int k = 0; k < 11; ++k)
				{
					const double a = rng.Next() * 2.0 * kPi;
					const Vec2 q = o + Vec2{ std::cos(a), std::sin(a) } * (kNeufPicsFootRadiusM - 8.0 + 8.0 * rng.Next());
					if (inBridge(q, kNeufPicsStairHalfWidthM + 7.0)) continue;
					const double hq = kNeufPicsAltarRiseM * (0.45 + 0.4 * rng.Next());
					PieceAbs(w, "Rock_Spire_Basalt_2", q, w.HeightAt(q) - 2.0, rng.Next() * 360.0, hq / kBasaltSideH, kSolid, 0);
					++spires;
				}
				// Sommet : monolithe au centre, autel devant lui face à l'escalier, cercle de sept pierres
				// (ouvert vers l'escalier), braseros en haut des marches.
				PieceAbs(w, "Oracle_Menhir_Giant_1", o, topY - 0.5, rng.Next() * 360.0, 0.6, kSolid, 0);
				PieceAbs(w, "Altar_Stone_1", o + bdir * 4.5, topY, YawFront(climb), 1.2, kSolid, 1);
				for (int k = 0; k < 7; ++k)
				{
					const double a = std::atan2(bdir.z, bdir.x) + (40.0 + k * 280.0 / 6.0) * kPi / 180.0;
					const Vec2 q = o + Vec2{ std::cos(a), std::sin(a) } * 8.5;
					PieceAbs(w, k % 2 ? "Standing_Stone_2" : "Standing_Stone_1", q, topY - 0.2, YawFront(o - q), 1.1, kSolid, 1);
				}
				for (int sd = -1; sd <= 1; sd += 2)
				{
					const Vec2 q = o + bdir * (kNeufPicsTopRadiusM - 1.0) + bside * (sd * (kNeufPicsStairHalfWidthM + 0.8));
					PieceAbs(w, "Brazier_Column_1", q, topY, 0.0, 1.0, kSolid, 1);
					Flame(w, r.id + "_autel_" + (sd > 0 ? "d" : "g"), q, topY + 2.0, 12.0, 2.0);
				}
				// Playtest NPK-06 (25/12/2026, BD : les Grands Vents tournent au sommet dans un éclat bleu ;
				// en jeu rien ne bougeait) : tourbillon pâle autour du monolithe (le client dessine
				// Oracle_Hole_Smoke réduit comme un vent, SmokeColumn::wind) et lueur bleue jour et nuit.
				PieceAbs(w, "Oracle_Hole_Smoke", o, topY, 0.0, 0.3, 0u, 0);
				for (int k = 0; k < 2; ++k)
				{
					PointLightDef glow;
					glow.id = r.id + "_vents_" + std::to_string(k);
					glow.position = o + bdir * (k ? -3.0 : 3.0);
					glow.y = topY + (k ? 14.0 : 3.5);
					glow.radiusM = k ? 40.0 : 18.0; glow.intensity = k ? 4.0 : 3.0;
					glow.r = 0.35; glow.g = 0.62; glow.b = 1.0;
					w.pointLights.push_back(glow);
				}
				w.Occupy(o, kNeufPicsFootRadiusM + 2.0);
				// --- 4. Pont de pierre à arches, de l'île à la rive.
				double shoreR = lake->radiusM * 0.9;
				while (shoreR < lake->radiusM * 1.35 && w.HeightAt(o + bdir * shoreR) < water + 0.4) shoreR += 2.0;
				// Playtest NPK-04 (25/12/2026, « infranchissable à pied depuis la rive ») : la rampe montait
				// de ≈ 4 m sur 16 m avec une dalle tous les 2 m, soit des marches de 0,77 m pour 0,30 m
				// franchissables. Rampes de kNeufPicsBridgeRampM commencées dans les terres, dalles tous les
				// mètres (marche ≤ 0,25 m), portées par un remblai jusqu'à l'eau.
				const double r0 = R - 18.0, r1 = shoreR + 18.0;
				const double deck = water + 4.5;
				const double yA = w.HeightAt(o + bdir * r0), yB = w.HeightAt(o + bdir * r1);
				auto deckAt = [&](double rr) {
					const double y0 = Lerp(yA, deck, SmoothStep(r0, r0 + kNeufPicsBridgeRampM, rr));
					return Lerp(y0, yB, SmoothStep(r1 - kNeufPicsBridgeRampM, r1, rr));
				};
				// Remblai : le sol monte sous la rampe, talus de 5 m de part et d'autre.
				ForEachSample(w, o, r1 + 2.0, [&](int i, int j, double) {
					const Vec2 d{ w.height.WorldX(i) - o.x, w.height.WorldZ(j) - o.z };
					const double along = d.x * bdir.x + d.z * bdir.z, lat = std::fabs(d.x * bside.x + d.z * bside.z);
					const bool island = along >= r0 && along <= R - 2.0, shore = along >= shoreR + 2.0 && along <= r1;
					if ((!island && !shore) || lat > 9.0) return;
					double& h = w.height.At(i, j);
					const double fill = deckAt(along) - 0.45;
					if (fill > h) h = Lerp(fill, h, SmoothStep(4.0, 9.0, lat));
				});
				const uint8_t kDeck = static_cast<uint8_t>(kSolid | kPiece);
				const double yaw = YawAlong(bdir);
				int deckTiles = 0;
				for (double rr = r0 + 1.0; rr < r1; rr += 1.0)
				{
					// Sur la rampe, une dalle tous les mètres ; sur le tablier plat, tous les deux mètres.
					const bool flat = std::fabs(deckAt(rr - 1.0) - deckAt(rr + 1.0)) < 0.02;
					const bool second = static_cast<int>(std::lround(rr - r0 - 1.0)) % 2 != 0;
					if (flat && second) continue;
					const double y = deckAt(rr);
					for (int v = -1; v <= 1; ++v)
					{
						PieceAbs(w, "Bridge_Stone_Deck_1", o + bdir * rr + bside * (v * 2.0), y, yaw, 1.0, kDeck, 0);
						++deckTiles;
					}
					if (second) continue; // parapets et emprise : tous les deux mètres
					for (int sd = -1; sd <= 1; sd += 2)
						PieceAbs(w, "Bridge_Stone_Parapet_1", o + bdir * rr + bside * (sd * 3.2), y, yaw, 1.0, kDeck, 0);
					w.Occupy(o + bdir * rr, 4.0);
				}
				// Arches et piles sur la partie au-dessus de l'eau (travées de ~10 m).
				const double w0 = R + 2.0, w1 = shoreR - 2.0;
				const int spans = std::max(3, static_cast<int>(std::round((w1 - w0) / 10.0)));
				const double sp = (w1 - w0) / spans;
				const double sc = Clamp(sp / 2.0, 1.0, 6.0);
				for (int u = 0; u < spans; ++u)
				{
					const double rr = w0 + (u + 0.5) * sp;
					for (int sd = -1; sd <= 1; sd += 2)
						PieceAbs(w, "Bridge_Stone_Arch_1", o + bdir * rr + bside * (sd * 3.05), deckAt(rr) - 3.0 * sc - 0.35, yaw, sc, 0u, 0);
				}
				for (int u = 0; u <= spans; ++u)
				{
					const double rr = w0 + u * sp;
					const double hgt = deckAt(rr) - (water - 0.6);
					PieceAbs(w, "Bridge_Stone_Pier_1", o + bdir * rr, water - 2.0, yaw, Clamp((hgt + 1.4) / 6.0, 0.6, 3.0), kSolid, 0);
				}
				// Braseros aux deux bouts du pont.
				for (double rr : { r0 - 3.0, r1 + 3.0 })
					for (int sd = -1; sd <= 1; sd += 2)
					{
						const Vec2 q = o + bdir * rr + bside * (sd * 4.5);
						PieceAbs(w, "Brazier_Column_1", q, w.HeightAt(q), 0.0, 1.0, kSolid, 1);
						Flame(w, r.id + "_pont_" + std::to_string(rr < R ? 0 : 1) + (sd > 0 ? "d" : "g"), q, w.HeightAt(q) + 2.0, 12.0, 2.0);
					}
				// --- 5. Rochers à demi immergés et petites aiguilles dans l'eau.
				static const char* rocks[] = { "Rock_Water_1", "Rock_Water_2", "Rock_Water_3" };
				for (int k = 0; k < 18; ++k)
				{
					const double a = rng.Next() * 2.0 * kPi;
					const Vec2 q = o + Vec2{ std::cos(a), std::sin(a) } * (R + 10.0 + 60.0 * rng.Next());
					if (inBridge(q, 12.0)) continue;
					const double scl = 2.0 + 1.5 * rng.Next();
					PieceAbs(w, rocks[k % 3], q, water + 0.6 - 1.7 * scl, rng.Next() * 360.0, scl, kSolid, 1);
				}
				for (int k = 0; k < 5; ++k)
				{
					const double a = rng.Next() * 2.0 * kPi;
					const Vec2 q = o + Vec2{ std::cos(a), std::sin(a) } * (R + 25.0 + 40.0 * rng.Next());
					if (inBridge(q, 14.0)) continue;
					PieceAbs(w, "Rock_Spire_Basalt_2", q, w.HeightAt(q) - 0.5, rng.Next() * 360.0, 0.25 + 0.15 * rng.Next(), kSolid, 0);
				}
				w.report.landmarks += 1;
				(void)spires; (void)deckTiles;
			}
		}

		/// Playtest FEY-09 — vrai si un lieu de genre \p kind est posé sur le sommet de \p a.
		bool SummitHasKind(const World& w, const AcropoleShape& a, const char* kind)
		{
			for (const PoiDef& q : w.pois)
				if (q.kind == kind && std::hypot(a.summit.x - q.center.x, a.summit.z - q.center.z) < a.topRadiusM) return true;
			return false;
		}

		/// Playtest FEY-09 — centre de l'arène posée au sommet d'une acropole.
		Vec2 ArenaCenterOnSummit(const AcropoleShape& a) { return AcropoleArenaCenter(a); }

		/// Cathédrale au sommet d'une ville perchée (BD-T2 p.7 : haute flèche visible de loin ;
		/// service `temple` du lore) : nef gothique (Church_Nave_1, 30 x 14 m) portail vers
		/// l'escalier \p u, clocher à flèche (Spire_Church_1) en façade, gargouilles aux angles,
		/// parvis à bancs et braseros, enseigne du temple. \p c : centre de la plateforme, \p topR :
		/// rayon de la plateforme. Effet de bord : w.scatter, w.pointLights, occupation de w.
		void BuildCathedral(World& w, const PoiDef& p, Vec2 c, Vec2 u, double topR, LandmarkRng& rng)
		{
			const Vec2 v{ -u.z, u.x };
			auto at = [&](double du, double dv) { return c + u * du + v * dv; };
			const uint8_t kMon = static_cast<uint8_t>(kSolid | kPiece | kOccluder);
			const double y = w.HeightAt(c);
			// Nef : centre à −6 m (chevet vers le revers), façade à +9 m ; clocher-porche dans l'axe,
			// devant la façade (BD : flèche dominant le piton).
			PieceAbs(w, "Church_Nave_1", at(-6.0, 0.0), y, YawFront(u), 1.0, kMon);
			PieceAbs(w, "Spire_Church_1", at(12.5, 0.0), y, YawFront(u), 1.0, kMon);
			for (int sg = -1; sg <= 1; sg += 2)
			{
				PieceAbs(w, "Gargoyle_1", at(8.9, sg * 7.2), y + 15.2, YawFront(v * static_cast<double>(sg)), 1.0, 0u, 1);
				PieceAbs(w, "Gargoyle_1", at(-20.9, sg * 7.2), y + 15.2, YawFront(v * static_cast<double>(sg)), 1.0, 0u, 1);
			}
			w.poiArrivals[p.id] = { at(27.0, 0.0) }; // FEY-20 (25/12/2026) : parvis, face au clocher
			// Parvis : bancs, braseros allumés, enseigne du temple à droite du clocher.
			for (int sg = -1; sg <= 1; sg += 2)
			{
				const Vec2 b = at(21.0, sg * 6.5);
				PieceAbs(w, "Brazier_Column_1", b, y, 0.0, 1.0, kSolid, 1);
				Flame(w, p.id + "_parvis_" + std::to_string(sg > 0 ? 1 : 0), b, y + 2.0, 12.0, 2.0);
				PieceAbs(w, "Bench", at(24.0, sg * 10.0), y, YawFront(v * static_cast<double>(-sg)), 1.0, kSolid, 1);
			}
			PieceAbs(w, "Sign_Service_temple", at(17.5, 6.0), y, YawFront(u), 1.0, kSolid, 1);
			for (int k = 0; k < 4; ++k)
			{
				const double a = rng.Next() * 2.0 * kPi, d = topR - 4.0 - rng.Next() * 4.0;
				const Vec2 q = c + Vec2{ std::cos(a), std::sin(a) } * d;
				if (std::fabs((q.x - c.x) * u.x + (q.z - c.z) * u.z) > 26.0) continue;
				PieceAbs(w, k % 2 ? "Tree_Cypress_2" : "Tree_Cypress_1", q, w.HeightAt(q), rng.Next() * 360.0, 0.8, kSolid, 1);
			}
			w.Occupy(c, topR);
		}
	}

	double ArenaFootprintM(const PoiDef& p) { return 64.0 * p.scale; }

	void BuildLandmarks(World& w)
	{
		for (PoiDef& p : w.pois) // non constant : l'arche de la Tour Carrée pose son arrivée (v1.0.149)
		{
			if (p.kind != "tour" && p.kind != "chateau" && p.kind != "phare" && p.kind != "cascade" && p.kind != "pont" && p.kind != "palais"
				&& p.kind != "arene" && p.kind != "cathedrale") continue;
			if (!w.OwnsPoint(p.center)) continue;
			LandmarkRng rng{ Hash(w.master.seed, HashString(p.id.c_str()), 7131) };
			const bool ruin = p.state == "ruine";
			// Orientation : vers la route la plus proche (porte, pont), sinon au hasard.
			Vec2 toward{ std::cos(rng.Next() * 2.0 * kPi), 0.0 };
			toward.z = std::sqrt(std::max(0.0, 1.0 - toward.x * toward.x));
			Vec2 roadDir = toward;
			double bd = 1e18;
			for (const Road& r : w.roads)
				for (size_t k = 0; k + 1 < r.points.size(); k += 3)
				{
					const double d = std::hypot(r.points[k].x - p.center.x, r.points[k].z - p.center.z);
					if (d < bd && d > 1.0)
					{
						bd = d;
						toward = (r.points[k] - p.center) * (1.0 / d);
						const Vec2 t = r.points[k + 1] - r.points[k];
						const double tl = std::hypot(t.x, t.z);
						if (tl > 1e-6) roadDir = t * (1.0 / tl);
					}
				}
			const std::string low = p.name;
			if (p.kind == "tour")
			{
				// Tour Carrée de la Lune Noire : trente étages (BD) ; tours de guet : 3 à 5.
				const bool carree = low.find("Carr") != std::string::npos;
				const int levels = carree ? 24 : 3 + static_cast<int>(rng.Next() * 3.0);
				BuildTower(w, p.center, (carree ? 5.0 : 3.0) * p.scale, levels, !carree, toward, ruin, rng);
				w.Occupy(p.center, (carree ? 8.0 : 5.0) * p.scale);
				// v1.0.149 — Tour Carrée : arche vers la Lune au cœur du rez-de-chaussée (portail
				// relié du master), face à la porte (même direction que BuildTower).
				if (!p.link.empty() && !ruin)
					BuildTowerArchPortal(w, p, toward);
			}
			else if (p.kind == "phare")
			{
				const double top = BuildTower(w, p.center, 3.0 * p.scale, 6, true, toward, ruin, rng, 0.0, true);
				if (!ruin)
				{
					// Feu du phare : lanterne et lumière en tête de tour.
					Piece(w, "Lantern_Wall", p.center + Vec2{ 3.0 * p.scale, 0.0 }, top - 1.0, 90.0, 1.4, false);
					PointLightDef L;
					L.id = p.id + "_feu"; L.position = p.center; L.y = w.HeightAt(p.center) + top + 1.0;
					L.radiusM = 45.0; L.intensity = 3.0; L.r = 1.0; L.g = 0.75; L.b = 0.35;
					w.pointLights.push_back(L);
				}
				w.Occupy(p.center, 5.0 * p.scale);
			}
			else if (p.kind == "chateau")
			{
				BuildCastle(w, p.center, p.scale, toward, ruin, rng);
				w.Occupy(p.center, 40.0 * p.scale);
			}
			else if (p.kind == "palais")
			{
				// v1.0.140 : sur la plateforme de l'acropole la plus proche (porte vers son
				// escalier) ; sans acropole, plateforme de 56 m tournée vers la route.
				const AcropoleShape* ac = nullptr;
				const TowerShape* tw = nullptr;
				for (const CityDef& c : w.cities)
				{
					if (c.acropole.enabled && std::hypot(c.acropole.summit.x - p.center.x, c.acropole.summit.z - p.center.z) < c.acropole.topRadiusM)
						ac = &c.acropole;
					if (c.tower.enabled && std::hypot(c.tower.center.x - p.center.x, c.tower.center.z - p.center.z) < c.tower.topRadiusM)
						tw = &c.tower;
				}
				// v1.0.143 : sommet d'une ville-tour (Magistrya) : palais du Magister, portail vers
				// l'arrivée de la cage d'escalier 0 (direction du ponton). v1.0.143 : le sommet de
				// l'aiguille n'est pas un plateau de heightmap (rocher en retrait, dallage posé par
				// BuildTowerCity à l'altitude du sommet) : les pièces du palais, posées par rapport
				// au sol, sont ramenées à un sol PLAT à cette altitude.
				if (tw)
				{
					const size_t s0 = w.scatter.size(), l0 = w.pointLights.size();
					BuildMagisterPalace(w, p, tw->center, Vec2{ std::cos(tw->entryRad), std::sin(tw->entryRad) }, tw->topRadiusM, rng);
					double summitY = 0.0;
					for (const CityDef& c : w.cities)
						if (&c.tower == tw) summitY = c.plateauY + tw->heightM;
					// Playtest MAG-13 (25/12/2026, « /tp palais du magister » enfoncé dans le tapis) : le
					// relief sous le palais est plus bas que son dallage ; arrivée sur le parvis, devant le
					// portail, à l'altitude du dallage (centre du joueur : + 0,9 m, marge 0,15 m).
					{
						const Vec2 out{ std::cos(tw->entryRad), std::sin(tw->entryRad) };
						w.poiArrivals[p.id] = { tw->center + out * (0.6 * tw->topRadiusM + 5.0), summitY + 1.05 };
					}
					// Pierre ocre orangé comme toute la ville (BD-T2 p.19-20) : les murs gris du kit
					// (tours et murs communs aux châteaux) passent au grès de Magistrya.
					const std::string grey = "/Wall_UnevenBrick_", ochre = "/Wall_Sandstone_";
					for (size_t k = s0; k < w.scatter.size(); ++k)
					{
						w.scatter[k].yOffset += summitY - w.HeightAt(w.scatter[k].position);
						const size_t at = w.scatter[k].mesh.find(grey);
						if (at != std::string::npos) w.scatter[k].mesh.replace(at, grey.size(), ochre);
					}
					for (size_t k = l0; k < w.pointLights.size(); ++k)
						w.pointLights[k].y += summitY - w.HeightAt(w.pointLights[k].position);
				}
				else
					BuildImperialPalace(w, p, ac ? ac->summit : p.center, ac ? ac->stairDir : toward, ac ? ac->topRadiusM : 56.0, rng);
			}
			else if (p.kind == "cathedrale")
			{
				// v1.0.144 : sur la plateforme de l'acropole la plus proche (portail vers son
				// escalier), comme le palais ; sans acropole, plateforme de 40 m tournée vers la route.
				const AcropoleShape* ac = nullptr;
				for (const CityDef& c : w.cities)
					if (c.acropole.enabled && std::hypot(c.acropole.summit.x - p.center.x, c.acropole.summit.z - p.center.z) < c.acropole.topRadiusM)
						ac = &c.acropole;
				// Playtest FEY-09 : avec une arène sur le même sommet, la cathédrale se range à côté.
				if (ac && SummitHasKind(w, *ac, "arene"))
					BuildCathedral(w, p, AcropoleCathedralCenter(*ac), ac->stairDir,
						std::max(26.0, ac->topRadiusM - AcropoleCathedralSideM(*ac)), rng);
				else
					BuildCathedral(w, p, ac ? ac->summit : p.center, ac ? ac->stairDir : toward, ac ? ac->topRadiusM : 40.0, rng);
			}
			else if (p.kind == "arene")
			{
				// v1.0.144 : entrée tournée vers la route la plus proche (à moins de 250 m : Feyhin,
				// route du pont), sinon vers la ville de la case ; geôles du côté opposé.
				Vec2 u = toward;
				if (bd > 250.0)
					for (const CityDef& c : w.cities)
						if (c.n == p.n && c.e == p.e)
						{
							const Vec2 d = c.center - p.center;
							const double l = std::hypot(d.x, d.z);
							if (l > 1.0) u = d * (1.0 / l);
						}
				// Geôles : revers ou flanc dont le bout (60 m) est le plus loin de l'eau (dalles hors
				// des berges) ; à égalité, le revers.
				Vec2 g = u * -1.0;
				double bestDry = -1.0;
				for (const Vec2 cand : { u * -1.0, Vec2{ -u.z, u.x }, Vec2{ u.z, -u.x } })
				{
					// Distance au bord de l'eau la plus courte des points de la galerie et des dalles.
					double dry = 1e9;
					for (double r : { 40.0, 60.0, 75.0 })
					{
						const Vec2 q = p.center + cand * (r * p.scale);
						for (const River& rv : w.rivers)
							for (size_t k = 0; k < rv.points.size(); k += 2)
								dry = std::min(dry, std::hypot(rv.points[k].x - q.x, rv.points[k].z - q.z) - rv.widthM[k] * 0.5);
						if (w.IsWater(q)) dry = -1.0;
					}
					if (dry > bestDry + 1.0) { bestDry = dry; g = cand; }
				}
				// Playtest FEY-09 (21/12/2026) : arène au sommet d'une acropole (Feyhin) : à côté de
				// l'axe de l'escalier, entrée vers l'escalier, geôles vers le revers (sur la plateforme).
				for (const CityDef& c : w.cities)
					if (c.acropole.enabled && std::hypot(c.acropole.summit.x - p.center.x, c.acropole.summit.z - p.center.z) < c.acropole.topRadiusM)
					{
						BuildArena(w, p, ArenaCenterOnSummit(c.acropole), c.acropole.stairDir, c.acropole.stairDir * -1.0, rng);
						u = Vec2{ 0.0, 0.0 };
					}
				if (u.x != 0.0 || u.z != 0.0) BuildArena(w, p, p.center, u, g, rng);
			}
			else if (p.kind == "cascade")
				BuildCascade(w, p, roadDir, rng);
			else if (p.kind == "pont")
			{
				const bool wood = p.name.find("bois") != std::string::npos || p.name.find("corde") != std::string::npos;
				BuildBridgeLandmark(w, p, roadDir, wood, ruin, rng);
			}
			++w.report.landmarks;
		}
		// v1.0.149 — lieux bâtis et petits lieux de la Lune (Lune.cpp ; sans effet ailleurs).
		BuildLunarLandmarks(w);
		BuildRiverIslets(w);
		BuildNeufPics(w);
	}

	// ---------------------------------------------------------------------------------
	// v1.0.135 — PETITS LIEUX DE DÉCOR : de quoi donner envie de quitter la route.
	// Treillis GLOBAL de ~1,1 km : au plus un petit lieu par case, tiré au hasard
	// (graine + case), sur les terres ouvertes, loin des routes, des villes, de l'eau et
	// des reliefs posés. Décor seul (aucune incidence sur le jeu : ni PNJ, ni cimetière).
	// ---------------------------------------------------------------------------------
	namespace
	{
		/// Cercle de pierres levées : 7 à 11 blocs dressés autour d'une pierre centrale.
		/// Effet de bord : w.scatter.
		void BuildStandingStones(World& w, Vec2 c, LandmarkRng& rng)
		{
			const int n = 7 + static_cast<int>(rng.Next() * 5.0);
			const double r = 6.5 + rng.Next() * 4.0;
			static const char* rocks[] = { "Rock_Medium_1", "Rock_Medium_2", "Rock_Medium_3" };
			for (int k = 0; k < n; ++k)
			{
				const double a = (k + 0.15 * rng.Next()) * 2.0 * kPi / n;
				if (rng.Next() < 0.12) continue; // une pierre tombée de-ci de-là
				ScatterDef s;
				s.mesh = std::string("meshes/props/") + rocks[k % 3] + ".gltf";
				s.position = c + Vec2{ std::cos(a), std::sin(a) } * r;
				s.scale = 1.9 + rng.Next() * 0.9;
				s.yawDeg = rng.Next() * 360.0;
				s.tiltDeg = rng.Next() * 8.0;
				s.yOffset = -0.2 * s.scale;
				s.flags = kSolid;
				s.cullClass = 0;
				w.scatter.push_back(std::move(s));
			}
			Piece(w, "Rock_Medium_2", c, -0.4, rng.Next() * 360.0, 2.6, true);
		}

		/// Ruine de ferme ou de chapelle : deux pans de mur en équerre, éboulis, poterie brisée.
		/// Effet de bord : w.scatter.
		void BuildSmallRuin(World& w, Vec2 c, LandmarkRng& rng)
		{
			const double a = rng.Next() * 2.0 * kPi;
			const Vec2 u{ std::cos(a), std::sin(a) }, v{ -std::sin(a), std::cos(a) };
			const double lu = 6.0 + rng.Next() * 5.0, lv = 4.0 + rng.Next() * 4.0;
			const Vec2 corner = c - u * (lu * 0.5) - v * (lv * 0.5);
			BuildWall(w, corner, corner + u * lu, 1 + (rng.Next() < 0.4 ? 1 : 0), true, false, rng);
			BuildWall(w, corner, corner + v * lv, 1, true, rng.Next() < 0.5, rng);
			for (int k = 0; k < 5; ++k)
			{
				const Vec2 p = c + u * ((rng.Next() - 0.3) * lu) + v * ((rng.Next() - 0.3) * lv);
				Piece(w, k % 2 ? "Prop_Brick3" : "Prop_Brick1", p, 0.0, rng.Next() * 360.0, 1.2 + rng.Next() * 0.6, false);
			}
			Piece(w, "Vase_Rubble_Medium", c + v * (lv * 0.2), 0.0, rng.Next() * 360.0, 1.0, false);
		}

		/// Campement abandonné : chariot, caisses, tonneaux, sac, chaudron sur un feu éteint.
		/// Effet de bord : w.scatter.
		void BuildCamp(World& w, Vec2 c, LandmarkRng& rng)
		{
			const double a = rng.Next() * 360.0;
			const Vec2 d{ std::cos(a * kPi / 180.0), std::sin(a * kPi / 180.0) };
			Piece(w, "Prop_Wagon", c + d * 4.5, 0.0, a, 1.0, true);
			Piece(w, "Cauldron", c, 0.0, rng.Next() * 360.0, 1.0, false);
			for (int k = 0; k < 6; ++k)
			{
				const double b = (k / 6.0) * 2.0 * kPi + rng.Next() * 0.3;
				Piece(w, "Rock_Medium_3", c + Vec2{ std::cos(b), std::sin(b) } * 1.1, -0.15, rng.Next() * 360.0, 0.25, false);
			}
			static const char* stuff[] = { "Crate_Wooden", "Barrel", "Bag", "FarmCrate_Empty", "Barrel_Apples", "Bucket_Wooden_1" };
			for (int k = 0; k < 5; ++k)
			{
				const double b = rng.Next() * 2.0 * kPi;
				Piece(w, stuff[static_cast<int>(rng.Next() * 6.0) % 6], c + Vec2{ std::cos(b), std::sin(b) } * (2.6 + rng.Next() * 2.0),
					0.0, rng.Next() * 360.0, 1.0, k < 2);
			}
			Piece(w, "Torch_Metal", c - d * 3.0, 0.0, 0.0, 1.0, false);
			// Atelier décors (BD T1 pl.4-6, 13, 15) : abri de toile et feu à broche.
			const Vec2 side{ -d.z, d.x };
			Piece(w, rng.Next() < 0.5 ? "Tent_Awning_1" : "Tent_Pavilion_1", c + side * 7.0, 0.0, a + 90.0, 1.0, true);
			Piece(w, "Campfire_Spit_1", c - side * 3.2, 0.0, rng.Next() * 360.0, 1.0, false);
			// Atelier décors T5 (pl.41) : mâts-torches aux abords du camp.
			Piece(w, "Torch_Pole_1", c + side * 5.0 - d * 1.0, 0.0, 0.0, 1.0, false);
			Piece(w, "Torch_Pole_1", c - side * 5.0 + d * 1.0, 0.0, 0.0, 1.0, false);
			// Atelier décors T4 (pl.39) : guérite de bois carrée, un camp sur trois.
			if (rng.Next() < 0.35) Piece(w, "Watchpost_Wood_1", c + d * 9.0 + side * 4.0, 0.0, a, 1.0, true);
			// Atelier décors T3 : baquet de bain (pl.5) ; chariot blindé de mercenaires (pl.25).
			Piece(w, "Tub_Wood_1", c + side * 3.5 + d * 2.5, 0.0, rng.Next() * 360.0, 1.0, true);
			if (rng.Next() < 0.15) Piece(w, "Wagon_Armored_1", c - d * 7.0, 0.0, a + 90.0, 1.0, true);
			// Atelier décors T2 : bûcher de fête (pl.23) dans un camp sur trois, bât de mulet.
			if (rng.Next() < 0.33) Piece(w, "Bonfire_Stack_1", c - side * 9.0 + d * 3.0, 0.0, rng.Next() * 360.0, 1.0, true);
			Piece(w, "PackSaddle_1", c + d * 2.4 - side * 1.5, 0.0, rng.Next() * 360.0, 1.0, false);
			// Atelier décors T8 (pl.37) : paillasses alignées près de l'abri de toile.
			for (int k = 0; k < 2; ++k)
				Piece(w, "Bed_Pallet_1", c + side * 4.4 - d * (3.0 + k * 1.1), 0.0, a, 1.0, false);
		}

		/// Champ de bataille abandonné (BD T1 pl.36-44) : débris de chariot, piques,
		/// mantelets, échelle d'assaut, palissade de pieux et un engin de siège.
		/// Effet de bord : w.scatter.
		void BuildBattlefield(World& w, Vec2 c, LandmarkRng& rng)
		{
			const double a = rng.Next() * 360.0;
			const Vec2 u{ std::cos(a * kPi / 180.0), std::sin(a * kPi / 180.0) }, v{ -u.z, u.x };
			// Engin de siège : catapulte, tour de siège ou trébuchet à contrepoids (BD T2 pl.33).
			const double eng = rng.Next();
			Piece(w, eng < 0.45 ? "Catapult_1" : (eng < 0.75 ? "SiegeTower_1" : "Trebuchet_1"), c, 0.0, a, 1.0, true);
			Piece(w, "Watchpost_Wood_1", c - v * 16.0 + u * 6.0, 0.0, a, 1.0, true);   // guérite (T4, pl.39)
			// Atelier décors T5 (pl.22, 31, 41) : chevaux de frise, baliste, ossements, mâts-torches.
			for (int k = -1; k <= 1; ++k)
				Piece(w, "Stakes_Chevaux_1", c - v * 12.0 + u * (k * 4.2), 0.0, a, 1.0, true);
			Piece(w, "Ballista_1", c + u * 9.0 + v * 6.0, 0.0, a + 90.0, 1.0, true);
			Piece(w, "Tent_Striped_1", c - u * 14.0 - v * 4.0, 0.0, a, 1.0, true);   // tente de commandement (T4, pl.39)
			// Atelier décors T6 (pl.8, 36, 48) : table de campagne à carte et liasses devant la
			// tente de commandement ; bûcher à poteau à l'écart.
			Piece(w, "Map_Table_1", c - u * 9.5 - v * 4.0, 0.0, a + 90.0, 1.0, true);
			Piece(w, "Paper_Stack_1", c - u * 9.5 - v * 5.6, 0.0, a, 1.0, false);
			Piece(w, "Pyre_Stake_1", c + u * 15.0 - v * 3.0, 0.0, a, 1.0, true);
			// Atelier décors T10 (pl.23, 38) : bélier couvert abandonné.
			Piece(w, "Battering_Ram_1", c + u * 14.0 + v * 10.5, 0.0, a, 1.0, true);
			for (int k = 0; k < 4; ++k)
			{
				const double b = rng.Next() * 2.0 * kPi;
				static const char* bones[] = { "Bones_Scatter_1", "Bones_Scatter_2", "Bones_Scatter_3" };
				Piece(w, bones[k % 3], c + Vec2{ std::cos(b), std::sin(b) } * (5.0 + rng.Next() * 14.0), 0.0, rng.Next() * 360.0, 1.0, false);
			}
			Piece(w, "Torch_Pole_1", c - v * 16.0 + u * 8.5, 0.0, 0.0, 1.0, false);
			// Atelier décors T8 (pl.21) : levée de terre étayée de planches face à l'engin.
			for (int k = -1; k <= 1; ++k)
				Piece(w, "Earthwork_Plank_1", c - v * 21.0 + u * (k * 6.0), 0.0, a, 1.0, true);
			for (int k = -2; k <= 2; ++k)   // ligne de palissade de campagne
				Piece(w, "Palisade_Stake_1", c + v * 14.0 + u * (k * 2.0), 0.0, a, 1.0, true);
			for (int k = 0; k < 4; ++k)
				Piece(w, "Mantlet_1", c + u * (-10.0 + k * 6.5) - v * (8.0 + rng.Next() * 3.0), 0.0, a + 180.0 + (rng.Next() - 0.5) * 30.0, 1.0, true);
			static const char* debris[] = { "Debris_Wheel_1", "Pike_Stake_1", "Pike_Stake_1", "SiegeLadder_1", "Shield_Wooden", "Prop_Brick2" };
			for (int k = 0; k < 9; ++k)
			{
				const double b = rng.Next() * 2.0 * kPi;
				const Vec2 p = c + Vec2{ std::cos(b), std::sin(b) } * (6.0 + rng.Next() * 16.0);
				Piece(w, debris[static_cast<int>(rng.Next() * 6.0) % 6], p, 0.0, rng.Next() * 360.0, 1.0, false);
			}
		}

		/// Champ clôturé (rectangle de clôtures, une entrée) avec caisses de récolte.
		/// Effet de bord : w.scatter.
		void BuildFencedField(World& w, Vec2 c, LandmarkRng& rng)
		{
			const double a = rng.Next() * 2.0 * kPi;
			const Vec2 u{ std::cos(a), std::sin(a) }, v{ -std::sin(a), std::cos(a) };
			const double hu = 12.0 + rng.Next() * 8.0, hv = 8.0 + rng.Next() * 6.0;
			const Vec2 cs[4] = { c - u * hu - v * hv, c + u * hu - v * hv, c + u * hu + v * hv, c - u * hu + v * hv };
			for (int e = 0; e < 4; ++e)
			{
				const Vec2 A = cs[e], B = cs[(e + 1) % 4];
				const double len = std::hypot(B.x - A.x, B.z - A.z);
				const int n = std::max(1, static_cast<int>(std::lround(len / 2.0)));
				const Vec2 dir = (B - A) * (1.0 / len);
				for (int k = 0; k < n; ++k)
				{
					if (e == 0 && k == n / 2) continue; // l'entrée
					Piece(w, "Prop_WoodenFence_Single", A + dir * ((k + 0.5) * len / n), 0.0, YawAlong(dir), len / n / 2.0, true);
				}
			}
			for (int k = 0; k < 3; ++k)
				Piece(w, k == 2 ? "FarmCrate_Carrot" : "FarmCrate_Apple", c + u * ((rng.Next() - 0.5) * hu) + v * ((rng.Next() - 0.5) * hv),
					0.0, rng.Next() * 360.0, 1.0, false);
		}
	}

	void BuildMicroLandmarks(World& w)
	{
		// Enfers, Intérieurs : rien (cartes nues, explicite) ; Lune (v1.0.149) : ses petits lieux
		// propres sont posés par BuildLunarLandmarks (Lune.cpp).
		if (IsInfernalMap(w.master) || IsInteriorMap(w.master) || IsLunarMap(w.master)) return;
		// Playtest MAP-03 (18/12/2026) : les lieux de l'annuaire de genre « camp » (Halte des
		// muletiers du col…) et « sanctuaire » (Calvaire des pèlerins…) n'avaient rien sur place.
		// Camp : même décor que les petits camps ; sanctuaire : autel de pierre, cierges et
		// pierres d'agenouillement. Posés avant les petits lieux (qui évitent la zone occupée).
		for (const PoiDef& p : w.pois)
		{
			if ((p.kind != "camp" && p.kind != "sanctuaire") || !w.OwnsPoint(p.center) || w.IsWater(p.center))
				continue;
			LandmarkRng rng{ Hash(w.master.seed, HashString(p.id.c_str()), 9241) };
			if (p.kind == "camp")
				BuildCamp(w, p.center, rng);
			else
			{
				const double a = rng.Next() * 360.0;
				const Vec2 d{ std::cos(a * kPi / 180.0), std::sin(a * kPi / 180.0) };
				const Vec2 side{ -d.z, d.x };
				Piece(w, "Shrine_Stone_1", p.center, 0.0, a, 1.0, true);
				Piece(w, "CandleStick_Stand", p.center + d * 1.8 + side * 1.4, 0.0, a, 1.0, false);
				Piece(w, "CandleStick_Stand", p.center + d * 1.8 - side * 1.4, 0.0, a, 1.0, false);
				for (int k = -1; k <= 1; ++k)
					Piece(w, "RockPath_Round_Small_1", p.center + d * 3.2 + side * (k * 0.9), -0.05, rng.Next() * 360.0, 1.0, false);
				Piece(w, "Gravestone_1", p.center - d * 4.5 + side * 2.5, 0.0, a, 1.0, true);
			}
			w.Occupy(p.center, 12.0);
			++w.report.microLandmarks;
		}
		const double step = 1100.0;
		const double sea = w.master.scale.seaLevelM;
		const int gi0 = static_cast<int>(std::floor(w.terrainOriginX / step)) - 1;
		const int gj0 = static_cast<int>(std::floor(w.terrainOriginZ / step)) - 1;
		const int n = static_cast<int>(w.terrainSizeM / step) + 3;
		for (int jj = 0; jj < n; ++jj)
			for (int ii = 0; ii < n; ++ii)
			{
				const int i = gi0 + ii, j = gj0 + jj;
				const uint64_t h = Hash(w.master.seed, 0xB0B1E5ull, static_cast<uint64_t>(static_cast<int64_t>(i)), static_cast<uint64_t>(static_cast<int64_t>(j)));
				if (ToUnit(h) > 0.8) continue; // ~4 cases sur 5 ont un petit lieu
				const Vec2 c{ (i + 0.15 + 0.7 * ToUnit(Mix64(h + 1))) * step, (j + 0.15 + 0.7 * ToUnit(Mix64(h + 2))) * step };
				if (!w.OwnsPoint(c)) continue;
				// Tout le petit lieu (≤ 30 m de rayon) reste dans la cellule : pas d'instance hors emprise.
				bool inside = true;
				for (const Vec2& d : { Vec2{ 40.0, 0.0 }, Vec2{ -40.0, 0.0 }, Vec2{ 0.0, 40.0 }, Vec2{ 0.0, -40.0 } })
					inside = inside && w.OwnsPoint(c + d);
				if (!inside) continue;
				const int bi = w.biome.IndexX(c.x), bj = w.biome.IndexZ(c.z);
				if (!w.biome.InBounds(bi, bj)) continue;
				const char code = EffectiveCover(w.biome.At(bi, bj), c.x, c.z, w.master.seed);
				const bool open = code == '.' || code == 'r' || code == 'p' || code == '^' || code == ':' || code == 'l' || code == 't' || code == 'o';
				if (!open) continue;
				const double alt = w.HeightAt(c);
				if (alt < sea + 3.0 || alt > 1900.0 || w.IsWater(c) || w.SlopeDegAt(c) > 12.0) continue;
				const int ri = w.roadDist.IndexX(c.x), rj = w.roadDist.IndexZ(c.z);
				if (w.roadDist.InBounds(ri, rj) && w.roadDist.At(ri, rj) < 35.0) continue;
				const int ui = w.urban.IndexX(c.x), uj = w.urban.IndexZ(c.z);
				if (w.urban.InBounds(ui, uj) && w.urban.At(ui, uj) != 0) continue;
				bool nearCity = false;
				for (const CityDef& ct : w.cities)
					if (std::hypot(c.x - ct.center.x, c.z - ct.center.z) < ct.radiusM + 250.0) { nearCity = true; break; }
				if (nearCity || w.IsOccupied(c, 30.0)) continue;
				bool calm = false; // abords des reliefs posés (gouffre, crevasse, colline) : intacts
				for (const WorldMaster::CalmZone& z : w.master.calmZones)
					if (std::hypot(c.x - z.center.x, c.z - z.center.z) < z.radiusM + 500.0) { calm = true; break; }
				if (calm) continue;
				LandmarkRng rng{ Mix64(h + 3) };
				const double t = rng.Next();
				if (t < 0.24) BuildStandingStones(w, c, rng);
				else if (t < 0.46) BuildSmallRuin(w, c, rng);
				else if (t < 0.64) BuildCamp(w, c, rng);
				else if (t < 0.78) BuildBattlefield(w, c, rng); // atelier décors (BD T1)
				else BuildFencedField(w, c, rng);
				w.Occupy(c, 24.0);
				++w.report.microLandmarks;
			}
	}
	void BuildCliffScree(World& w)
	{
		// Playtest FAL-02 (20/12/2026 soir, « pas de rochers au pied, la plage de sable remonte
		// directement contre la paroi ») : blocs éboulés au pied des falaises de craie, en grappes
		// irrégulières, sur une grille de 6 m tirée au hasard (graine de la case). Hors de l'eau,
		// des routes et des places déjà prises.
		// Blocs de 96 m qui touchent la bande de la paroi (élargie de 40 m) : seuls ceux-là sont
		// parcourus finement (la plupart des cellules n'ont aucune falaise).
		const double block = 96.0, step = 6.0;
		const int nb = static_cast<int>(std::ceil(w.terrainSizeM / block));
		std::vector<uint8_t> hit(static_cast<size_t>(nb) * nb, 0);
		bool any = false;
		for (int bj = 0; bj < nb; ++bj)
			for (int bi = 0; bi < nb; ++bi)
			{
				bool touch = false;
				for (int sj = 0; sj <= 2 && !touch; ++sj)
					for (int si = 0; si <= 2 && !touch; ++si)
					{
						const double sx = w.terrainOriginX + (bi + 0.5 * si) * block, sz = w.terrainOriginZ + (bj + 0.5 * sj) * block;
						touch = FalaiseWallAt(w.master, sx, sz, 60.0) > 0.0 || FalaiseFootAt(w.master, sx, sz) > 0.0;
					}
				if (touch)
				{
					hit[static_cast<size_t>(bj) * nb + bi] = 1;
					any = true;
				}
			}
		if (!any) return;
		const int perBlock = static_cast<int>(block / step);
		const int n = nb * perBlock;
		static const char* kRocks[] = { "Rock_Medium_1", "Rock_Medium_2", "Rock_Medium_3", "Rock_Mossy_1" };
		int placed = 0;
		for (int j = 0; j < n; ++j)
			for (int i = 0; i < n; ++i)
			{
				if (!hit[static_cast<size_t>(j / perBlock) * nb + static_cast<size_t>(i / perBlock)]) continue;
				const uint64_t h = Hash(w.master.seed, 0xFA1202ull, static_cast<uint64_t>(static_cast<int64_t>(i) + (static_cast<int64_t>(w.cell.e) << 20)),
					static_cast<uint64_t>(static_cast<int64_t>(j) + (static_cast<int64_t>(w.cell.n) << 20)));
				const Vec2 p{ w.terrainOriginX + (i + ToUnit(Mix64(h + 1))) * step, w.terrainOriginZ + (j + ToUnit(Mix64(h + 2))) * step };
				if (!w.OwnsPoint(p)) continue;
				const double foot = FalaiseFootAt(w.master, p.x, p.z);
				if (foot < 0.35 || ToUnit(h) > 0.55 * foot) continue;
				if (w.IsWater(p) || w.IsOccupied(p, 1.5)) continue;
				const int ri = w.roadDist.IndexX(p.x), rj = w.roadDist.IndexZ(p.z);
				if (w.roadDist.InBounds(ri, rj) && w.roadDist.At(ri, rj) < 4.0f) continue;
				const double scale = 1.2 + 2.6 * ToUnit(Mix64(h + 3)) * ToUnit(Mix64(h + 4)); // surtout petits, quelques gros
				const char* mesh = kRocks[static_cast<int>(ToUnit(Mix64(h + 5)) * 4.0) % 4];
				toolbox::PlaceProp(w, mesh, p, ToUnit(Mix64(h + 6)) * 360.0, scale, toolbox::kSolid, toolbox::kCullMedium,
					0.45 * scale, -0.25 * scale, (ToUnit(Mix64(h + 7)) - 0.5) * 24.0);
				w.Occupy(p, 0.8 * scale);
				++placed;
			}
		(void)placed;
	}
}

