// tools/world_gen — LA SALLE DES ÉCHOS, donjon instancié de l'Oracle (atelier du propriétaire
// du 07/12/2026, lot 2 : « un vrai donjon de plusieurs minutes avec des salles et des couloirs »).
//
// Cellule de la carte instanciée « interieurs », jouée en un exemplaire par groupe (5 joueurs,
// modèle « salle_echos » de world/instances/instance_templates.json). La salle unique de la
// v1.0.146 devient l'ARÈNE finale d'un donjon de six sections creusé dans une masse de roche.
//
// Plan (repère de l'arène o = centre du lieu ; x vers l'est, z vers le nord ; mètres) :
//
//      z
//   126|        [S3 niche]
//    90|        (Archives)====ouest=====(  Puits des  )[Seuil]====(coude)
//      |            ||                  ( Questions   ) balcon       ||
//    36|            ||                       ||   [S1 alcôve]        ||
//    10|            ||                   (Palier)=====galerie=====(Chœur)
//     0| (ARÈNE)==(Antichambre)
//      +---0---------80-----------------178-190--------240---------300----> x
//
// Parcours du groupe : Seuil (arrivée, vue plongeante sur le Puits) -> couloir est -> salle du
// Chœur fêlé (groupe lié) -> galerie -> Palier (répit, levier de l'alcôve) -> rampe du Puits des
// Questions -> Archives (Archiviste, énigme des quatre leviers) -> Antichambre (répit, levier du
// raccourci vers le Seuil) -> Arène (Gardien des Échos, minuterie lancée à l'entrée).
// Secrets : S1 alcôve de la galerie (herse, levier du Palier), S2 fond du Puits (trappe de la
// rampe), S3 niche des Archives (derrière un cristal sans collision).
//
// Tout est posé avec la boîte à outils (Toolbox.h, docs/world/BOITE_A_OUTILS.md). Le relief n'a
// qu'un point tous les ≈ 4,9 m : les couloirs font 16 m de large (trois points au moins) et les
// parois sont les falaises de la masse de roche. Comportement des rencontres :
// game/data/encounters/encounters.json ; objectifs et minuterie : instance_templates.json.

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
		namespace tb = toolbox;

		constexpr double kPi = 3.14159265358979323846;

		// --- Arène (proportions de la salle v1.0.141, inchangées) --------------------------
		constexpr double kEchoR = 28.0;          ///< cratère de l'arène (rayon, m)
		constexpr double kEchoScale = 0.54;      ///< parois et colonnes (rayon 24 m, 21,6 m de haut)
		constexpr double kVaultPerR = 0.58 / 28.0; ///< échelle d'Oracle_Vault par mètre de rayon de salle
		constexpr double kVaultRise = 40.0;      ///< point bas de la voûte au-dessus du sol, par unité d'échelle (m)

		// --- Masse de roche ------------------------------------------------------------------
		constexpr double kMassY = 420.0;         ///< dessus de la masse (m) : 72 m au-dessus du Seuil
		constexpr double kMassR = 600.0;         ///< rayon de la masse autour de l'arène
		constexpr double kMassBlendR = 900.0;    ///< raccord avec le relief de la cellule

		// --- Altitudes des sols (m). Le donjon DESCEND du Seuil à l'arène. --------------------
		constexpr double kArenaY = 300.0;        ///< arène (inchangée : loin du plafond height_scale_m)
		constexpr double kAnteY = 304.0;         ///< Antichambre
		constexpr double kArchY = 308.0;         ///< Archives
		constexpr double kWellLowY = 316.0;      ///< bas de la rampe du Puits (trouée ouest)
		constexpr double kWellTopY = 336.0;      ///< haut de la rampe (palier du Puits)
		constexpr double kPitY = 296.0;          ///< fond du Puits (secret S2)
		constexpr double kLandingY = 338.0;      ///< Palier (répit)
		constexpr double kAlcoveY = 339.0;       ///< alcôve S1 et sa liaison
		constexpr double kChoirY = 340.0;        ///< salle du Chœur fêlé
		constexpr double kCornerY = 344.0;       ///< coude du couloir est
		constexpr double kSeuilY = 348.0;        ///< Seuil (arrivée)

		constexpr double kCorrHalfW = 8.0;       ///< demi-largeur des couloirs (16 m : ≥ 3 points de relief)
		constexpr double kWellIn = 12.0;         ///< Puits : bord intérieur de la rampe (m)
		constexpr double kWellOut = 36.0;        ///< Puits : bord extérieur de la rampe (m)
		constexpr double kRampSweepDeg = 240.0;  ///< rampe : de 270° (sud) à 150° en passant par l'est

		// --- Archétypes (game/data/creatures/archetypes.json) ---------------------------------
		constexpr uint32_t kGuardian = 170u;     ///< Gardien des Échos (boss, rencontre « gardien_echos »)
		constexpr uint32_t kEcho = 171u;         ///< Écho de cristal (garde de l'arène)
		constexpr uint32_t kWanderer = 172u;     ///< Écho errant (couloirs)
		constexpr uint32_t kArchivist = 174u;    ///< Archiviste des Échos (mini-boss, rencontre « archiviste_echos »)
		constexpr uint32_t kChoirVoice = 176u;   ///< Voix du Chœur fêlé (groupe lié « choeur_fele »)
		constexpr uint32_t kSentinel = 177u;     ///< Sentinelle de cristal (élite : herses et trouée)

		// --- Sources de butin des coffres (game/data/loot/loot_tables.txt) --------------------
		constexpr uint32_t kLootAlcove = 9001u, kLootPit = 9002u, kLootNiche = 9003u, kLootRiddle = 9004u;

		Vec2 Dir(double a) { return { std::cos(a), std::sin(a) }; }
		Vec2 DirDeg(double deg) { return Dir(deg * kPi / 180.0); }
		double Len(Vec2 a) { return std::hypot(a.x, a.z); }

		/// Salle ronde à sol plat (repère de l'arène).
		struct Room { Vec2 c; double r; double y; };
		/// Couloir droit de \p a à \p b (repère de l'arène), sol en pente régulière de ya à yb.
		struct Corridor { Vec2 a, b; double ya, yb; };

		// Salles (le Seuil mord de 4 m sur le Puits : son bord ouest est le balcon). Le relief
		// s'incline sur la dernière maille avant la paroi : rien ne se pose à moins de 5 m du bord.
		constexpr Room kArena{ { 0.0, 0.0 }, kEchoR, kArenaY };
		constexpr Room kAnte{ { 80.0, 0.0 }, 14.0, kAnteY };
		constexpr Room kArchives{ { 80.0, 90.0 }, 22.0, kArchY };
		constexpr Room kNiche{ { 80.0, 116.0 }, 9.0, kArchY };      ///< secret S3
		constexpr Room kSeuil{ { 236.0, 90.0 }, 14.0, kSeuilY };
		constexpr Room kCorner{ { 300.0, 90.0 }, 10.0, kCornerY };
		constexpr Room kChoir{ { 300.0, 10.0 }, 16.0, kChoirY };
		constexpr Room kLanding{ { 178.0, 10.0 }, 14.0, kLandingY };
		constexpr Room kAlcove{ { 240.0, 36.0 }, 9.0, kAlcoveY };   ///< secret S1
		constexpr Room kRooms[] = { kArena, kAnte, kArchives, kNiche, kSeuil, kCorner, kChoir, kLanding, kAlcove };
		constexpr Vec2 kWell{ 190.0, 90.0 };                         ///< centre du Puits des Questions

		// Couloirs, dans l'ordre du parcours (extrémités sur le bord des salles).
		constexpr Corridor kEastCorr{ { 248.0, 90.0 }, { 292.0, 90.0 }, kSeuilY, kCornerY };
		constexpr Corridor kSouthCorr{ { 300.0, 82.0 }, { 300.0, 24.0 }, kCornerY, kChoirY };
		constexpr Corridor kGallery{ { 286.0, 10.0 }, { 190.0, 10.0 }, kChoirY, kLandingY };
		constexpr Corridor kAlcoveLink{ { 240.0, 16.0 }, { 240.0, 30.0 }, kAlcoveY, kAlcoveY };
		constexpr Corridor kWellCorr{ { 178.0, 22.0 }, { 178.0, 62.0 }, kLandingY, kWellTopY };
		constexpr Corridor kWestCorr{ { 156.0, 90.0 }, { 100.0, 90.0 }, kWellLowY, kArchY };
		constexpr Corridor kRiddleCorr{ { 80.0, 70.0 }, { 80.0, 12.0 }, kArchY, kAnteY };
		constexpr Corridor kArenaCorr{ { 68.0, 0.0 }, { 26.0, 0.0 }, kAnteY, kArenaY };
		constexpr Corridor kCorridors[] = { kEastCorr, kSouthCorr, kGallery, kAlcoveLink, kWellCorr, kWestCorr,
			kRiddleCorr, kArenaCorr };

		/// Altitude de la rampe du Puits à l'angle \p deg (0° = est, 90° = nord) : palier haut
		/// de 210° à 270°, descente régulière de 270° à 150° par l'est, trouée basse de 150° à 210°.
		double WellRampY(double deg)
		{
			double a = std::fmod(deg, 360.0);
			if (a < 0.0) a += 360.0;
			const double t = std::fmod(a - 270.0 + 360.0, 360.0);
			if (t <= kRampSweepDeg) return Lerp(kWellTopY, kWellLowY, t / kRampSweepDeg);
			return a < 210.0 ? kWellLowY : kWellTopY;
		}

		/// Sol du donjon au point \p q (repère de l'arène). \return faux : roche pleine.
		/// Ordre : salles, Puits, couloirs (les salles l'emportent : leurs sols restent plats).
		bool DungeonFloorAt(Vec2 q, double& outY)
		{
			for (const Room& r : kRooms)
				if (Len(q - r.c) < r.r) { outY = r.y; return true; }
			const Vec2 d = q - kWell;
			const double dr = Len(d);
			if (dr < kWellIn) { outY = kPitY; return true; }
			if (dr < kWellOut) { outY = WellRampY(std::atan2(d.z, d.x) * 180.0 / kPi); return true; }
			for (const Corridor& c : kCorridors)
			{
				const Vec2 ab = c.b - c.a;
				const double len = Len(ab);
				const Vec2 u = ab * (1.0 / len);
				const Vec2 ap = q - c.a;
				const double along = ap.x * u.x + ap.z * u.z;
				const double side = ap.z * u.x - ap.x * u.z;
				if (along < 0.0 || along > len || std::fabs(side) > kCorrHalfW) continue;
				outY = Lerp(c.ya, c.yb, along / len);
				return true;
			}
			return false;
		}
	}

	void BuildOracleEchoHall(World& w, CityDef& c, SettlementLayout& L)
	{
		Rng rng(Hash(w.master.seed, HashString(c.id.c_str()), 1146));
		const Vec2 o = c.center;
		c.plateauY = kArenaY;
		const Vec2 east{ 1.0, 0.0 }, west{ -1.0, 0.0 }, north{ 0.0, 1.0 }, south{ 0.0, -1.0 };
		/// Point du plan (repère de l'arène) -> position GLOBALE.
		auto At = [&](double x, double z) { return Vec2{ o.x + x, o.z + z }; };
		auto AtV = [&](Vec2 q) { return Vec2{ o.x + q.x, o.z + q.z }; };

		// ------------------------------------------------------------------------------------
		// 1. Relief : masse de roche, salles, Puits et couloirs (peinture 3 : dallage ; 1 : roche).
		// ------------------------------------------------------------------------------------
		if (w.paint.data.empty())
			w.paint.Init(w.height.width, w.height.height, w.height.originX, w.height.originZ, w.height.step, uint8_t(0));
		const int i0 = std::max(0, w.height.IndexX(o.x - kMassBlendR)), i1 = std::min(w.height.width - 1, w.height.IndexX(o.x + kMassBlendR));
		const int j0 = std::max(0, w.height.IndexZ(o.z - kMassBlendR)), j1 = std::min(w.height.height - 1, w.height.IndexZ(o.z + kMassBlendR));
		for (int j = j0; j <= j1; ++j)
			for (int i = i0; i <= i1; ++i)
			{
				const Vec2 q{ w.height.WorldX(i) - o.x, w.height.WorldZ(j) - o.z };
				const double d = Len(q);
				double& h = w.height.At(i, j);
				double floor = 0.0;
				if (DungeonFloorAt(q, floor)) { h = floor; w.paint.At(i, j) = 3; }
				else if (d < kMassR) { h = kMassY; w.paint.At(i, j) = 1; }
				else if (d < kMassBlendR) h = Lerp(kMassY, h, SmoothStep(kMassR, kMassBlendR, d));
				if (d < kMassR && w.urban.InBounds(i, j) && w.urban.At(i, j) == 0) w.urban.At(i, j) = 1;
			}

		// ------------------------------------------------------------------------------------
		// 2. Aides de pose (boîte à outils)
		// ------------------------------------------------------------------------------------
		/// Décor dont le point bas est à \p yAbove mètres au-dessus du sol \p floorY.
		auto Above = [&](const char* mesh, Vec2 p, double yaw, double scale, uint8_t flags, uint8_t cull, double colR,
				double floorY, double yAbove) {
			tb::PlaceProp(w, mesh, p, yaw, scale, flags, cull, colR, floorY + yAbove - w.HeightAt(p));
		};
		/// Voûte d'une salle de rayon \p r (m) dont le sol est à \p floorY.
		auto Vault = [&](Vec2 p, double r, double floorY) {
			const double s = kVaultPerR * r;
			Above("Oracle_Vault", p, rng.Range(0.0, 360.0), s, 0, tb::kCullFar, 0.0, floorY, kVaultRise * s);
		};
		int lightSeq = 0;
		/// Lueur bleue de cristal à \p yAbove mètres au-dessus du sol \p floorY.
		auto BlueLight = [&](Vec2 p, double floorY, double yAbove, double radius, double intensity) {
			tb::PlaceLight(w, c.id + "_lueur_" + std::to_string(lightSeq++), p, floorY + yAbove, radius, intensity, 0.45, 0.62, 1.0);
		};
		/// Lueur chaude d'un feu de répit (allumée en permanence : la salle est sans jour).
		auto WarmLight = [&](Vec2 p, double floorY, double radius) {
			tb::PlaceLight(w, c.id + "_feu_" + std::to_string(lightSeq++), p, floorY + 1.6, radius, 2.0, 1.0, 0.58, 0.22, "torch");
		};
		/// Amas de cristal lumineux (collision automatique) posé sur le sol \p floorY.
		auto Crystal = [&](Vec2 p, double floorY, bool big) {
			tb::Place(w, big ? "cristal_amas_2" : "cristal_amas_1", p, rng.Range(0.0, 360.0), big ? 1.0 : 0.8);
			BlueLight(p, floorY, 3.2, big ? 13.0 : 10.0, 1.5);
		};
		/// Encadrement d'une herse en travers d'un couloir d'axe \p u : deux pans de paroi sculptée
		/// (solides) ne laissent qu'une baie de \p kGateW mètres au milieu, que la herse ferme.
		constexpr double kGateW = 8.0;       // baie : herse à l'échelle 2 (8 m × 11,9 m), sous la voûte
		constexpr double kFrameScale = 0.3;  // pan d'Oracle_Hall_Wall : 5,7 m de large, 12 m de haut
		auto GateFrame = [&](const std::string& id, Vec2 p, Vec2 u, double floorY) {
			const Vec2 n{ -u.z, u.x };
			const double half = 9.51 * kFrameScale;
			for (int side = -1; side <= 1; side += 2)
			{
				const Vec2 q = p + n * (side * (kGateW * 0.5 + half));
				Above("Oracle_Hall_Wall", q, tb::YawFacing(u), kFrameScale, static_cast<uint8_t>(tb::kSolid | tb::kPiece),
					tb::kCullFar, 0.0, floorY, 0.0);
				// Le pan mord sur la pente de la paroi : un bloqueur invisible garantit la fermeture.
				tb::PlaceBlockerBox(w, id + (side < 0 ? "_cadre_g" : "_cadre_d"), q, n, half + 0.4, 0.7, floorY - 2.0, 16.0);
			}
		};
		int spawnSeq = 0;
		/// Créature d'exemplaire (aucune réapparition dans une carte instanciée).
		auto Mob = [&](const std::string& id, uint32_t archetype, Vec2 p, double floorY, double leashM) {
			SpawnerDef s;
			s.id = id.empty() ? c.id + "_mob_" + std::to_string(spawnSeq++) : id;
			s.archetypeId = archetype; s.position = p; s.y = floorY; s.count = 1; s.respawnSec = 3600; s.leashM = leashM;
			w.spawners.push_back(std::move(s));
		};
		int caveSeq = 0; ///< numéro du prochain coin de grotte (variante du kit, identifiants)
		/// Habillage d'un couloir : voûtes tous les 9 m, éclats de cristal lumineux en quinconce,
		/// colonnes aux deux bouts.
		auto DressCorridor = [&](const Corridor& k) {
			const Vec2 ab = k.b - k.a;
			const double len = Len(ab);
			const Vec2 u = ab * (1.0 / len);
			const Vec2 n{ -u.z, u.x };
			const int vaults = std::max(1, static_cast<int>(std::lround(len / 9.0)));
			for (int i = 0; i <= vaults; ++i)
			{
				const double t = static_cast<double>(i) / vaults;
				Vault(AtV(k.a + ab * t), 10.0, Lerp(k.ya, k.yb, t));
			}
			const int marks = std::max(1, static_cast<int>(len / 14.0));
			for (int i = 0; i < marks; ++i)
			{
				const double t = (i + 0.5) / marks;
				const double y = Lerp(k.ya, k.yb, t);
				const Vec2 p = AtV(k.a + ab * t + n * ((i % 2) ? 5.2 : -5.2));
				tb::Place(w, i % 3 == 0 ? "cristal_amas_petit" : "cristal_eclat", p, rng.Range(0.0, 360.0), rng.Range(0.9, 1.3));
				BlueLight(p, y, 2.4, 11.0, 1.3);
				// 10/12/2026 — kit d'ambiance « grotte » (docs/world/BOITE_A_OUTILS.md §9) sur la paroi
				// d'en face : champignons, rochers, vasque, stalagmites, et stalactites sous la voûte
				// (10 m). Couloirs de 30 m et plus seulement (le court couloir de l'alcôve porte une
				// herse et son cadre). Le milieu du couloir (±3 m) reste libre.
				if (len >= 30.0)
				{
					const double side = (i % 2) ? -1.0 : 1.0;
					tb::KitFrame frame;
					frame.origin = AtV(k.a + ab * t + n * (side * 6.6));
					frame.into = n * -side; frame.right = u;
					const std::vector<tb::KitItem> cave = tb::CaveKit(caveSeq, 10.0);
					tb::PlaceKit(w, frame, cave, c.id + "_grotte_" + std::to_string(caveSeq));
					++caveSeq;
				}
			}
		};

		// ------------------------------------------------------------------------------------
		// 3. Section 1 — LE SEUIL : arrivée, balcon sur le Puits, stèle des objectifs, sortie.
		// ------------------------------------------------------------------------------------
		{
			const Vec2 s = AtV(kSeuil.c);
			Vault(s, kSeuil.r, kSeuilY);
			// Balcon : garde-corps invisible au bord du vide (la rampe passe 20 m plus bas).
			tb::PlaceBlockerSegment(w, c.id + "_balcon", At(226.5, 78.0), At(226.5, 102.0), kSeuilY - 2.0, 6.0, 0.6);
			tb::Place(w, "brasero_colonne", At(229.5, 84.0), 0.0, 1.0, c.id + "_brasero_balcon_s");
			tb::Place(w, "brasero_colonne", At(229.5, 96.0), 0.0, 1.0, c.id + "_brasero_balcon_n");
			WarmLight(At(229.5, 84.0), kSeuilY, 9.0);
			WarmLight(At(229.5, 96.0), kSeuilY, 9.0);
			tb::Place(w, "stele_decompte", At(241.5, 96.0), tb::YawFacing(Vec2{ -0.7, -0.7 }));
			BlueLight(s, kSeuilY, 7.0, 20.0, 1.8);
			tb::Place(w, "ossements", At(242.0, 85.0), rng.Range(0.0, 360.0));
			// Arrivée du groupe : face au Puits (vue plongeante sur la rampe).
			tb::PlaceInstanceArrival(w, c.id, At(240.0, 90.0), kSeuilY + 0.05, west);
			tb::PlaceInstanceExit(w, c.id + "_sortie", "Salle des Echos (sortie du Seuil)", At(236.0, 82.5), kSeuilY, north,
				VortexDef::Kind::Raid);
		}

		// ------------------------------------------------------------------------------------
		// 4. Couloir est, coude, couloir sud : premiers échos errants.
		// ------------------------------------------------------------------------------------
		DressCorridor(kEastCorr);
		Vault(AtV(kCorner.c), kCorner.r, kCornerY);
		Crystal(At(305.0, 95.0), kCornerY, true);
		DressCorridor(kSouthCorr);
		Mob("", kWanderer, At(272.0, 90.0), Lerp(kSeuilY, kCornerY, 24.0 / 44.0), 14.0);
		Mob("", kWanderer, At(298.0, 86.0), kCornerY, 12.0);
		Mob("", kWanderer, At(300.0, 52.0), Lerp(kCornerY, kChoirY, 30.0 / 58.0), 14.0);

		// ------------------------------------------------------------------------------------
		// 5. Section 2 — LA SALLE DU CHŒUR FÊLÉ : trois Voix liées (elles tombent ensemble).
		// ------------------------------------------------------------------------------------
		{
			const Vec2 s = AtV(kChoir.c);
			Vault(s, kChoir.r, kChoirY);
			BlueLight(s, kChoirY, 9.0, 24.0, 2.0);
			for (int k = 0; k < 3; ++k)
			{
				const Vec2 d = DirDeg(90.0 + k * 120.0);
				Mob(c.id + "_voix_" + std::to_string(k), kChoirVoice, s + d * 6.5, kChoirY, 16.0);
				tb::Place(w, "piedestal", s + d * 11.5, tb::YawFacing(d * -1.0), 1.4);
				Crystal(s + DirDeg(150.0 + k * 120.0) * 12.0, kChoirY, k == 0);
			}
			tb::Place(w, "ossements", s + Vec2{ 3.0, -9.0 }, rng.Range(0.0, 360.0));
		}

		// ------------------------------------------------------------------------------------
		// 6. Galerie et alcôve S1 (herse commandée par le levier du Palier).
		// ------------------------------------------------------------------------------------
		DressCorridor(kGallery);
		Mob("", kWanderer, At(268.0, 12.0), Lerp(kChoirY, kLandingY, 18.0 / 96.0), 14.0);
		Mob("", kWanderer, At(226.0, 8.0), Lerp(kChoirY, kLandingY, 60.0 / 96.0), 14.0);
		Mob("", kWanderer, At(204.0, 12.0), Lerp(kChoirY, kLandingY, 82.0 / 96.0), 14.0);
		Mob("", kSentinel, At(240.0, 12.0), kAlcoveY, 10.0);
		{
			Vault(AtV(kAlcove.c), kAlcove.r, kAlcoveY);
			Vault(At(240.0, 23.0), 10.0, kAlcoveY);
			tb::MechanismSpec gate;
			gate.id = c.id + "_herse_alcove"; gate.name = "Herse de l'alcôve";
			gate.p = At(240.0, 21.0); gate.groundY = kAlcoveY; gate.yawDeg = tb::YawAlong(east);
			gate.notice = "Une herse se lève quelque part dans la galerie.";
			tb::PlaceGate(w, gate, kGateW);
			GateFrame(gate.id, gate.p, north, kAlcoveY);
			tb::MechanismSpec chest;
			chest.id = c.id + "_coffre_alcove"; chest.name = "Coffre de l'alcôve";
			chest.p = At(240.0, 41.0); chest.groundY = kAlcoveY; chest.yawDeg = tb::YawFacing(south);
			chest.event = c.id + ":secret";
			tb::PlaceLootChest(w, chest, kLootAlcove);
			Crystal(At(234.5, 38.0), kAlcoveY, false);
			tb::Place(w, "ossements", At(244.0, 36.0), rng.Range(0.0, 360.0));
		}

		// ------------------------------------------------------------------------------------
		// 7. Section 3 — LE PALIER : premier répit, levier de l'alcôve.
		// ------------------------------------------------------------------------------------
		{
			const Vec2 s = AtV(kLanding.c);
			Vault(s, kLanding.r, kLandingY);
			tb::Place(w, "feu_de_camp", s + Vec2{ -3.0, -2.0 }, 0.0, 1.0, c.id + "_feu_palier");
			WarmLight(s + Vec2{ -3.0, -2.0 }, kLandingY, 14.0);
			tb::Place(w, "lit_paillasse", s + Vec2{ -6.5, 1.5 }, 80.0);
			tb::Place(w, "lit_paillasse", s + Vec2{ -5.0, -6.0 }, 35.0);
			tb::Place(w, "caisse", s + Vec2{ 1.5, -7.5 }, 20.0);
			tb::Place(w, "tonneau", s + Vec2{ 3.2, -7.0 }, 0.0);
			tb::Place(w, "ossements", s + Vec2{ 5.5, -4.5 }, rng.Range(0.0, 360.0));
			tb::MechanismSpec lever;
			lever.id = c.id + "_levier_alcove"; lever.name = "Levier du Palier";
			lever.p = s + Vec2{ 5.0, -6.0 }; lever.groundY = kLandingY; lever.yawDeg = tb::YawFacing(Vec2{ -0.6, 0.8 });
			tb::PlaceLever(w, lever, { c.id + "_herse_alcove" });
		}
		DressCorridor(kWellCorr);
		Mob("", kWanderer, At(176.0, 36.0), Lerp(kLandingY, kWellTopY, 14.0 / 40.0), 12.0);
		Mob("", kWanderer, At(180.0, 50.0), Lerp(kLandingY, kWellTopY, 28.0 / 40.0), 12.0);

		// ------------------------------------------------------------------------------------
		// 8. Section 4 — LE PUITS DES QUESTIONS : rampe en hélice, fond secret S2 (trappe).
		// ------------------------------------------------------------------------------------
		{
			const Vec2 s = AtV(kWell);
			Vault(s, kWellOut + 2.0, kWellTopY);
			// Garde-corps invisible au bord intérieur de la rampe (le fond est 20 à 40 m plus bas).
			constexpr int kRail = 24;
			for (int k = 0; k < kRail; ++k)
			{
				const double a0 = k * 360.0 / kRail, a1 = (k + 1) * 360.0 / kRail;
				const double base = std::min(WellRampY(a0 + 0.01), WellRampY(a1 - 0.01)) - 3.0;
				tb::PlaceBlockerSegment(w, c.id + "_puits_garde_" + std::to_string(k), s + DirDeg(a0) * (kWellIn + 1.5),
					s + DirDeg(a1) * (kWellIn + 1.5), base, 10.0, 0.6);
			}
			// Marche de 20 m entre le palier haut et la trouée basse (angle 210°) : fermée.
			tb::PlaceBlockerSegment(w, c.id + "_puits_marche", s + DirDeg(210.0) * (kWellIn - 1.0),
				s + DirDeg(210.0) * (kWellOut + 2.0), kWellLowY - 2.0, 30.0, 0.8);
			// Lumières : une par quart de rampe, à mi-largeur, plus le fond du puits.
			for (int k = 0; k < 8; ++k)
			{
				const double a = 285.0 + k * 30.0;
				const Vec2 p = s + DirDeg(a) * (kWellOut - 3.5);
				tb::Place(w, k % 2 ? "cristal_amas_moyen" : "cristal_amas_petit", p, rng.Range(0.0, 360.0), 1.1);
				BlueLight(p, WellRampY(a), 3.0, 14.0, 1.5);
			}
			BlueLight(s, kPitY, 6.0, 16.0, 2.2);
			// Échos errants de la rampe (du haut vers le bas) et sentinelle de la trouée ouest.
			const double mobAngles[] = { 300.0, 350.0, 45.0, 100.0 };
			for (double a : mobAngles) Mob("", kWanderer, s + DirDeg(a) * 23.0, WellRampY(a), 12.0);
			Mob("", kSentinel, s + DirDeg(180.0) * 24.0, kWellLowY, 12.0);
			// S2 — trappe au bord extérieur de la rampe ; ouverte, elle mène au fond du Puits.
			const double trapA = 62.0;
			const Vec2 trapP = s + DirDeg(trapA) * 31.0;
			tb::MechanismSpec trap;
			trap.id = c.id + "_trappe_puits"; trap.name = "Trappe de la rampe";
			trap.p = trapP; trap.groundY = WellRampY(trapA); trap.yawDeg = tb::YawFacing(DirDeg(trapA) * -1.0);
			tb::PlaceTrapdoor(w, trap);
			tb::PassageSpec down;
			down.id = c.id + "_trappe_descente"; down.name = "Trappe de la rampe (descente au fond du Puits)";
			down.from = trapP; down.fromY = trap.groundY; down.radiusM = 1.4;
			down.to = s + Vec2{ 0.0, 4.0 }; down.toY = kPitY; down.toFacing = south;
			down.requiresMechanism = trap.id;
			tb::PlacePassage(w, down);
			tb::PassageSpec up;
			up.id = c.id + "_puits_remontee"; up.name = "Fond du Puits (remontée sur la rampe)";
			up.from = s + Vec2{ 0.0, -6.5 }; up.fromY = kPitY; up.radiusM = 1.6;
			up.to = s + DirDeg(trapA + 12.0) * 24.0; up.toY = WellRampY(trapA + 12.0); up.toFacing = DirDeg(trapA + 102.0);
			tb::PlacePassage(w, up);
			tb::PlaceVortex(w, up.from, kPitY, north, VortexDef::Kind::Quest, {}, 1.6);
			tb::MechanismSpec chest;
			chest.id = c.id + "_coffre_puits"; chest.name = "Coffre du fond du Puits";
			chest.p = s + Vec2{ 5.0, 1.0 }; chest.groundY = kPitY; chest.yawDeg = tb::YawFacing(west);
			chest.event = c.id + ":secret";
			tb::PlaceLootChest(w, chest, kLootPit);
			tb::Place(w, "ossements", s + Vec2{ -4.0, 2.0 }, rng.Range(0.0, 360.0));
			tb::Place(w, "ossements", s + Vec2{ 2.0, -3.0 }, rng.Range(0.0, 360.0));
			// 10/12/2026 — kit d'ambiance « crypte » (docs/world/BOITE_A_OUTILS.md §9) : le fond
			// secret du Puits devient une sépulture oubliée. Adossé à l'ouest (à 7 m du centre : le
			// relief remonte au-delà), loin de l'arrivée (0, 4), de la sortie (0, -6,5) et du coffre.
			{
				tb::KitFrame frame;
				frame.origin = s + Vec2{ -7.0, -0.5 }; frame.into = east; frame.right = south;
				const std::vector<tb::KitItem> crypt = tb::CryptKit();
				tb::PlaceKit(w, frame, crypt, c.id + "_crypte");
			}
		}
		DressCorridor(kWestCorr);
		Mob("", kWanderer, At(138.0, 88.0), Lerp(kWellLowY, kArchY, 18.0 / 56.0), 12.0);
		Mob("", kWanderer, At(118.0, 92.0), Lerp(kWellLowY, kArchY, 38.0 / 56.0), 12.0);

		// ------------------------------------------------------------------------------------
		// 9. Section 5 — LES ARCHIVES : Archiviste, énigme des quatre leviers, niche S3.
		// ------------------------------------------------------------------------------------
		{
			const Vec2 s = AtV(kArchives.c);
			Vault(s, kArchives.r, kArchY);
			Vault(AtV(kNiche.c), kNiche.r, kArchY);
			BlueLight(s, kArchY, 11.0, 30.0, 2.2);
			Mob(c.id + "_archiviste", kArchivist, s, kArchY, 18.0);
			Mob("", kWanderer, s + Vec2{ 9.0, 7.0 }, kArchY, 12.0);
			Mob("", kWanderer, s + Vec2{ -9.0, -7.0 }, kArchY, 12.0);
			// Rayonnages et tables de pierre le long de la paroi.
			for (int k = 0; k < 8; ++k)
			{
				const double a = 22.5 + k * 45.0;
				if (std::fabs(a - 90.0) < 30.0 || std::fabs(a - 270.0) < 30.0 || a < 30.0 || a > 330.0) continue; // passages
				const Vec2 d = DirDeg(a);
				tb::Place(w, "bibliotheque", s + d * 18.5, tb::YawFacing(d * -1.0), 1.3);
			}
			tb::Place(w, "table_pierre", s + Vec2{ 0.0, 7.0 }, 0.0, 1.2);
			tb::Place(w, "table_pierre", s + Vec2{ 0.0, -7.0 }, 0.0, 1.2);
			// Énigme : quatre leviers, chacun marqué d'une à quatre lueurs. La herse du couloir
			// de l'Antichambre ne se lève que s'ils sont abaissés dans l'ordre des lueurs.
			struct LeverPlace { const char* key; double angleDeg; int marks; };
			const LeverPlace levers[] = { { "a", 45.0, 2 }, { "b", 135.0, 4 }, { "c", 225.0, 1 }, { "d", 315.0, 3 } };
			std::vector<std::string> order(4);
			for (const LeverPlace& lp : levers)
			{
				const Vec2 d = DirDeg(lp.angleDeg);
				const Vec2 p = s + d * 13.5;
				tb::MechanismSpec lever;
				lever.id = c.id + "_levier_" + lp.key; lever.name = "Levier des Archives";
				lever.p = p; lever.groundY = kArchY; lever.yawDeg = tb::YawFacing(d * -1.0);
				tb::PlaceLever(w, lever);
				order[static_cast<size_t>(lp.marks - 1)] = lever.id;
				const Vec2 t{ -d.z, d.x };
				for (int m = 0; m < lp.marks; ++m)
				{
					const Vec2 mp = p + d * 2.4 + t * ((m - (lp.marks - 1) * 0.5) * 1.3);
					tb::Place(w, "cristal_eclat", mp, rng.Range(0.0, 360.0), 0.8);
					tb::PlaceLight(w, c.id + "_marque_" + lp.key + std::to_string(m), mp, kArchY + 1.3, 3.2, 1.6, 0.55, 0.9, 1.0);
				}
			}
			tb::MechanismSpec gate;
			gate.id = c.id + "_herse_archives"; gate.name = "Herse des Archives";
			gate.p = At(80.0, 44.0); gate.groundY = Lerp(kArchY, kAnteY, 26.0 / 58.0); gate.yawDeg = tb::YawAlong(east);
			gate.event = c.id + ":enigme";
			gate.notice = "Les quatre questions ont été posées dans l'ordre : la herse des Archives se lève.";
			tb::PlaceGate(w, gate, kGateW, order);
			GateFrame(gate.id, gate.p, south, gate.groundY);
			// Stèle de l'énigme (indice), à l'entrée du couloir fermé.
			{
				InteractableDef d;
				d.x = s.x + 6.5; d.z = s.z - 17.0; d.radius = 2.2; d.npc = false;
				d.label = "Stèle des quatre questions";
				d.message = "Quatre questions furent posées à l'Oracle. Abaisse les leviers dans l'ordre où elles le furent : "
					"une lueur, puis deux, puis trois, puis quatre. Une erreur, et tout est à refaire.";
				d.mesh = "meshes/props/Tally_Stele_1.gltf"; d.yawDeg = tb::YawFacing(Vec2{ -0.3, 0.95 });
				w.Occupy(Vec2{ d.x, d.z }, 1.0);
				w.interactables.push_back(std::move(d));
			}
			// S3 — niche derrière un grand cristal SANS collision (on le traverse).
			tb::PlaceProp(w, "Oracle_Crystal_Cluster_2", At(77.0, 109.5), 40.0, 1.25, 0, tb::kCullMedium);
			tb::PlaceProp(w, "Oracle_Crystal_Cluster_2", At(83.5, 110.0), 200.0, 1.15, 0, tb::kCullMedium);
			BlueLight(At(80.0, 108.0), kArchY, 3.5, 12.0, 1.6);
			tb::MechanismSpec chest;
			chest.id = c.id + "_coffre_niche"; chest.name = "Coffre de la niche";
			chest.p = At(80.0, 120.5); chest.groundY = kArchY; chest.yawDeg = tb::YawFacing(south);
			chest.event = c.id + ":secret";
			tb::PlaceLootChest(w, chest, kLootNiche);
			{
				InteractableDef d;
				d.x = o.x + 75.0; d.z = o.z + 117.5; d.radius = 2.2; d.npc = false;
				d.label = "Dalle gravée";
				d.message = "« Ici l'Oracle garde l'écho de ceux qui sont repartis sans réponse. Le Gardien ne frappe pas : "
					"il répète. Fais taire ses voix avant la fin du chant. »";
				d.mesh = "meshes/props/Tally_Stele_1.gltf"; d.yawDeg = tb::YawFacing(Vec2{ 0.8, -0.6 });
				w.interactables.push_back(std::move(d));
			}
			BlueLight(AtV(kNiche.c), kArchY, 4.0, 12.0, 1.4);
		}
		DressCorridor(kRiddleCorr);
		Mob("", kSentinel, At(80.0, 30.0), Lerp(kArchY, kAnteY, 40.0 / 58.0), 10.0);

		// ------------------------------------------------------------------------------------
		// 10. Section 6 — L'ANTICHAMBRE : second répit, coffre de l'énigme, raccourci du Seuil.
		// ------------------------------------------------------------------------------------
		{
			const Vec2 s = AtV(kAnte.c);
			Vault(s, kAnte.r, kAnteY);
			tb::Place(w, "feu_de_camp", s + Vec2{ 2.0, -1.0 }, 0.0, 1.0, c.id + "_feu_antichambre");
			WarmLight(s + Vec2{ 2.0, -1.0 }, kAnteY, 16.0);
			tb::Place(w, "banc", s + Vec2{ 2.0, -4.5 }, 0.0);
			tb::Place(w, "banc", s + Vec2{ 5.5, -1.0 }, 90.0);
			tb::Place(w, "ossements", s + Vec2{ -6.0, 5.0 }, rng.Range(0.0, 360.0));
			tb::MechanismSpec chest;
			chest.id = c.id + "_coffre_enigme"; chest.name = "Coffre de l'Antichambre";
			chest.p = s + Vec2{ -6.0, -5.0 }; chest.groundY = kAnteY; chest.yawDeg = tb::YawFacing(Vec2{ 0.7, 0.7 });
			// Récompense de l'énigme : GROS coffre, butin tiré entre les joueurs du groupe.
			tb::PlaceLootChest(w, chest, kLootRiddle, tb::LootShare::Roll);
			// Raccourci : le levier ouvre un passage dans les deux sens entre l'Antichambre et le
			// Seuil (retour rapide au Gardien après une défaite).
			tb::MechanismSpec lever;
			lever.id = c.id + "_levier_raccourci"; lever.name = "Levier du raccourci";
			lever.p = s + Vec2{ 0.0, -8.5 }; lever.groundY = kAnteY; lever.yawDeg = tb::YawFacing(Vec2{ -0.6, 0.8 });
			lever.notice = "Un passage s'ouvre entre le Seuil et l'Antichambre.";
			tb::PlaceLever(w, lever);
			tb::PassageSpec go;
			go.id = c.id + "_raccourci_aller"; go.name = "Raccourci du Seuil vers l'Antichambre";
			go.from = At(233.0, 97.0); go.fromY = kSeuilY; go.radiusM = 1.8;
			go.to = s + Vec2{ 5.0, 6.0 }; go.toY = kAnteY; go.toFacing = west;
			go.requiresMechanism = lever.id;
			go.deniedMessage = "Ce passage est scellé : un levier, au fond du donjon, doit d'abord être abaissé.";
			tb::PlacePassage(w, go);
			// 09/12/2026 : les deux vortex du raccourci n'apparaissent qu'une fois le levier abaissé
			// (au Seuil, on ne voit donc d'abord que la sortie violette).
			tb::PlaceVortex(w, go.from, kSeuilY, south, VortexDef::Kind::Quest, {}, 1.8, lever.id);
			tb::PassageSpec back;
			back.id = c.id + "_raccourci_retour"; back.name = "Raccourci de l'Antichambre vers le Seuil";
			back.from = s + Vec2{ 7.5, -3.5 }; back.fromY = kAnteY; back.radiusM = 1.8;
			back.to = At(241.0, 93.0); back.toY = kSeuilY; back.toFacing = west;
			back.requiresMechanism = lever.id;
			tb::PlacePassage(w, back);
			tb::PlaceVortex(w, back.from, kAnteY, west, VortexDef::Kind::Quest, {}, 1.8, lever.id);
		}
		DressCorridor(kArenaCorr);

		// ------------------------------------------------------------------------------------
		// 11. L'ARÈNE : Gardien des Échos et ses quatre échos (salle de la v1.0.141, ouverte à l'est).
		// ------------------------------------------------------------------------------------
		{
			constexpr int kPanels = 16;
			constexpr double kWallR = 44.5;
			for (int i = 0; i < kPanels; ++i)
			{
				const double a = i * 2.0 * kPi / kPanels;
				const Vec2 d = Dir(a);
				// Le panneau de l'est laisse passer le couloir de l'Antichambre.
				if (i != 0)
					Above("Oracle_Hall_Wall", o + d * ((kWallR + 0.79) * kEchoScale), tb::YawFacing(d * -1.0), kEchoScale,
						static_cast<uint8_t>(tb::kSolid | tb::kPiece), tb::kCullFar, 0.0, kArenaY, 0.0);
				const Vec2 dc = Dir(a + kPi / kPanels);
				Above("Oracle_Hall_Column", o + dc * ((kWallR - 2.2) * kEchoScale), tb::YawFacing(dc * -1.0), kEchoScale, tb::kSolid,
					tb::kCullFar, 1.8 * kEchoScale, kArenaY, 0.0);
			}
			Vault(o, kEchoR, kArenaY);
			tb::PlaceLight(w, c.id + "_porte", o + east * 19.0, kArenaY + 6.0, 16.0, 1.8, 0.45, 0.6, 1.0);
			tb::PlaceLight(w, c.id + "_salle", o, kArenaY + 10.0, 32.0, 2.6, 0.45, 0.65, 1.0);
			for (int k = 0; k < 6; ++k)
			{
				const Vec2 d = Dir(k * kPi / 3.0 + 0.5);
				const Vec2 cp = o + d * rng.Range(17.0, 19.5);
				if (d.x > 0.8) continue; // entrée du couloir libre
				tb::Place(w, k % 2 ? "cristal_amas_1" : "cristal_amas_2", cp, rng.Range(0.0, 360.0));
				tb::PlaceLight(w, c.id + "_cristal_" + std::to_string(k), cp + (o - cp) * 0.15, kArenaY + 3.5, 12.0, 1.6, 0.35, 0.6, 1.0);
			}
			Mob("quete_" + c.id + "_gardien_echos", kGuardian, o, kArenaY, 14.0);
			for (int k = 0; k < 4; ++k)
				Mob(c.id + "_echo_" + std::to_string(k), kEcho, o + Dir(k * kPi / 2.0 + kPi / 4.0) * 9.0, kArenaY, 10.0);
			// Entrée de l'arène : lance la minuterie du chant (instance_templates.json, after_event).
			tb::MechanismSpec zone;
			zone.id = c.id + "_zone_arene"; zone.name = "Entrée de l'arène";
			zone.p = o + east * 19.0; zone.groundY = kArenaY;
			zone.event = "enter:arene";
			zone.notice = "Le Gardien des Échos s'éveille. Son chant s'achèvera dans dix minutes : faites-le taire avant.";
			tb::PlaceTriggerZone(w, zone, 7.0);
			tb::PlaceInstanceExit(w, c.id + "_sortie_arene", "Salle des Echos (sortie de l'arene)", o + west * 20.5, kArenaY, east,
				VortexDef::Kind::Raid);
		}

		// ------------------------------------------------------------------------------------
		// 12. Ambiance : tout le donjon est sans jour (une seule zone, cœur plein sur 250 m).
		// ------------------------------------------------------------------------------------
		{
			AmbianceZoneDef z;
			z.id = c.id + "_salle";
			z.label = "Salle des Échos";
			z.center = At(150.0, 50.0); z.radiusM = 330.0;
			z.floorY = kPitY - 2.0; z.topY = kMassY + 6.0; z.darkness = 0.9;
			w.ambianceZones.push_back(z);
		}
		// ------------------------------------------------------------------------------------
		// 13. Autocontrôle : tout ce que le shard place par son altitude doit être sur un sol plat
		//     (à 0,6 m près). Un écart signale un objet trop près d'une paroi.
		// ------------------------------------------------------------------------------------
		{
			auto CheckY = [&](const std::string& what, Vec2 p, double y) {
				if (std::fabs(w.HeightAt(p) - y) > 0.6)
					w.Warn("salle des Echos : " + what + " hors du sol plat (" + std::to_string(w.HeightAt(p) - y) + " m)");
			};
			for (const SpawnerDef& s : w.spawners) CheckY("creature " + s.id, s.position, s.y);
			for (const MechanismGenDef& m : w.mechanisms) CheckY("mecanisme " + m.id, m.position, m.y);
			for (const PassageDef& p : w.passages)
			{
				CheckY("passage " + p.id, p.position, p.y);
				CheckY("arrivee du passage " + p.id, p.destination, p.destY);
			}
			for (const InstanceEntryDef& e : w.instanceEntries) CheckY("arrivee de l'exemplaire", e.position, e.y);
		}
		w.crystalLayer = true;
		c.radiusM = kEchoR;
		L.startSpot = At(240.0, 90.0);
		L.startYawDeg = tb::YawFacing(west);
	}
}
