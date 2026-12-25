// tools/world_gen — Camp de l'Oracle bâti selon le plan (lore v1.0.136, docs/world/LORE_BD.md §16.62).
//
// Remplace, pour une agglomération de mise en page `layout: "oracle"` du master (le Camp de
// l'Oracle, N000_E000), le village générique (maisons européennes, palissade ronde) par la
// disposition du « Plan de l'Oracle, extérieur » (vue de dessus, nord en haut) :
//   1. le ROCHER (tumulus, « énorme aérolithe ») : v1.0.145, bloc ARRONDI et irrégulier d'environ
//      300 m de large (grand axe SE-NO, ≈ 100-114 m de haut ; avant : masse octogonale à facettes,
//      parois de ≈ 62 m à ≈ 74°, couronne à facettes jusqu'à
//      ≈ 90 m), au centre d'une vaste plaine aride aplanie (650 m, raccord jusqu'à 1 100 m) ;
//   7. ESCALIERS blancs (v1.0.146 : HUIT à nouveau, N à NO ; v1.0.145 : deux, SO et E), rampe de terrain sous des pièces
//      Stairs_Exterior_Straight, jusqu'à un palier et une PORTE fermée (façade de pierre, porte
//      ronde, rosace) ; la porte du SO, au bout du chemin des échoppes, est « la » porte de la BD ;
//   5. cinq TENTES PYRAMIDALES au pied du rocher (l'une est le temple ; v1.0.145 : les deux qui
//      encadrent la grande porte du SO sont grandes, ≈ 20 m, fanion à la pointe, BD-T2 p.44) ;
//   4. l'« océan de tentes » : rangs serrés de grandes tentes de pèlerins (Tent_Pilgrim_* ×1,5)
//      et de pavillons ronds (blanc rayé, vert, bleu, pointu ×1,8) en anneaux concentriques, du
//      chemin de ronde jusqu'à ≈ 430 m, traversés de ruelles étroites qui mènent à de petites
//      places (feu, fanion ou bannière, bagages) ou finissent en cul-de-sac (playtest du
//      20/12/2026 soir, ORA-50 à ORA-52) ;
//   6. une vingtaine de MENHIRS bleus épars dans la plaine (v1.0.145 : 430-860 m, irréguliers ;
//      avant : grand cercle de 440-540 m) ;
//   3. au SUD-OUEST, le chemin d'arrivée (Passe des Dragons) bordé des échoppes des faux devins ;
//   9. les services du camp, en tentes et en étals : auberge (grand pavillon), potions, armes,
//      armures, temple, cimetière, cinq écuries (enclos).
// Les routes du lore qui arrivaient au centre s'arrêtent au chemin de ronde du pied du rocher.
//
// v1.0.141 (demande du propriétaire du 25/11/2026, planches T1-P003..005, T2-P044..046,
// T3-P005..007) :
//   - rocher en CRISTAL BLEU : couche de cristal du terrain (zone.json crystal_layer, rendu
//     client) et dalles de cristal maillées sur les parois et la couronne ;
//   - huit grandes portes réinterprétées (Oracle_Door_Grand : vantaux peints, sans visage) sur
//     socle de brique (Oracle_Door_Podium) ; escaliers ramenés à 6 m de large ; 12/12/2026 :
//     chaque porte porte une phase de lune (Oracle_Door_Grand_Phase_<p>, porte SO ouverte :
//     Oracle_Gate_Grand_Open_Phase_<p>), cycle complet autour du rocher (OracleMoonPhase) ;
//   - SALLE DE L'ORACLE creusée au cœur du rocher (sol au niveau des portes) : parois
//     sculptées, colonnes, dais gravé, colonne de brume figée et de lumière, chaînes, voûte
//     de cristal ; on y entre à pied par la porte SO, OUVERTE à tous depuis le 09/12/2026
//     (Oracle_Gate_Grand_Open ; la salle n'est ni une quête ni un raid : ni passage, ni
//     vortex — décision du propriétaire, LORE_BD §16.79) ;
//   - SALLE DES ÉCHOS sous la facette est : raid (Gardien des Échos et échos de cristal),
//     entrée par la porte E (quête « L'Épreuve des Échos », seul ou en groupe : v1.0.147) ;
//   - PNJ de quête : veilleur de la grande porte (dehors), prêtresse du dais (dedans) ;
//   - camp extérieur : tentes de couleur, mâts à fanions, feux éclairés la nuit, bassins
//     des pèlerins (eau) et abreuvoirs, menhirs bleus ramenés à 3-5 m (T2-P044).
// Les portes restent fermées au rendu : c'est le shard qui fait passer (passages.json).
// Tentes de pèlerins modélisées (atelier décors, 23/11/2026) ; pavillon de l'auberge, échoppes et
// tentes pyramidales en panneaux Overhang_Roof_Plaster inclinés (deux ou quatre pans). Pas de matériau bleu : roche de l'Oracle en couches « roche » et « neige » (pâle)
// du splat, lumières ponctuelles bleues (portes, flancs, couronne, menhirs).

#include "WorldGenContext.h"
#include "Toolbox.h"
#include "Random.h"

#include <zone_builder/JsonDocument.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <unordered_map>

namespace tools::world_gen
{
	namespace
	{
		constexpr double kPi = 3.14159265358979323846;
		constexpr uint8_t kSolid = 1u, kPiece = 2u, kOccluder = 4u; ///< bits de ScatterInstance::flags
		/// Rayon de collision des amas de cristaux : 0 = empreinte automatique du mesh côté
		/// client (05/12/2026). Les rayons fixes (1,2 à 1,8 m) étaient plus petits que
		/// Oracle_Crystal_Cluster_2 (≈ 3 m autour du pivot) : on entrait dans les cristaux.
		constexpr double kCrystalAutoR = 0.0;
		/// Marches blanches (escaliers extérieurs et grand escalier de la salle) : pièces de
		/// bâtiment solides (06/12/2026). Le relief de la rampe, échantillonné tous les ≈ 5 m,
		/// s'affaisse sous ces escaliers de 6 à 12 m de large : on s'enfonçait dans les marches.
		/// Le client pose les marches du catalogue (collision/building_pieces.json).
		constexpr uint8_t kStairFlags = static_cast<uint8_t>(kSolid | kPiece);

		// --- Plan de l'Oracle (mètres, repère du rocher) ---------------------------------
		constexpr double kApothem = 150.0;   ///< rayon moyen du pied du rocher (plan : ≈ 300 m de large)
		// (v1.0.145 : kWallH, kWallRun et kCrownH de l'octogone retirés, cf. BoulderH.)
		constexpr double kDoorH = 22.0;      ///< palier des portes au-dessus de la plaine
		constexpr double kLandOut = 4.0;     ///< bord extérieur du palier (s, m, depuis le pied)
		constexpr double kLandIn = -10.0;    ///< fond de l'entaille du palier (s, m ; v1.0.141 : -16 -> -10)
		constexpr double kLandHalfW = 11.0;  ///< demi-largeur du palier
		constexpr double kStairRun = 44.0;   ///< longueur de l'escalier (pente 1/2 : 2 m par pièce de 4 m)
		constexpr double kStairHalfW = 3.0;  ///< demi-largeur de l'escalier (v1.0.141 : 6 m de large, 2 pièces de 3 m, T2-P046)
		constexpr double kDoorS = -9.4;      ///< plan de la grande porte (s, m ; dos contre le fond de l'entaille)
		/// 06/12/2026 — dégagement derrière le fond de l'entaille (m). Le relief n'a qu'un point
		/// tous les ≈ 4,9 m : une paroi verticale y devient une pente lissée sur ≈ 7 m (diagonale
		/// d'une maille), qui enterrait jusqu'à 26 m de roche sur les portes hors de l'axe des
		/// mailles (seule la porte E restait visible). Le palier est prolongé à plat de 7,5 m
		/// derrière le fond ; une paroi sculptée solide (Oracle_Hall_Wall) ferme l'entaille juste
		/// derrière la porte et cache ce creux.
		constexpr double kNotchClear = 7.5;
		constexpr double kBackWallSc = 1.2;  ///< échelle de la paroi du fond (22,6 m de large, 48 m de haut)
		/// Centre de la paroi du fond (s, m) : face avant contre le dos de la porte (0,8 m d'épaisseur
		/// de demi-porte, 1,84 m de demi-épaisseur du panneau à l'échelle 1).
		constexpr double kBackWallS = kDoorS - 0.8 - 1.84 * kBackWallSc + 0.1;
		constexpr double kPodiumS = -3.0;    ///< centre du socle de brique (s, m ; 12 m de profondeur)
		constexpr double kPassInS = -6.5;    ///< déclencheur du passage d'entrée, devant la porte (s, m)
		constexpr double kPassOutS = 0.5;    ///< arrivée du passage de sortie, sur le palier (s, m)
		/// 09/12/2026 — vortex d'une porte : dans le plan de la porte, 1 m devant les vantaux
		/// (s, m). Le déclencheur reste en kPassInS (rayon 2,5 m : il couvre le vortex).
		constexpr double kDoorVortexS = kDoorS + 1.0;
		/// 09/12/2026 — porte sud-ouest OUVERTE (Oracle_Gate_Grand_Open). Le modèle est centré
		/// sur son emprise (encadrement + vantaux rabattus) : son encadrement est 1,875 m en
		/// avant de son origine.
		constexpr double kOpenGateFrameOff = 1.875;
		constexpr double kOpenGateSideSc = 0.6;   ///< piédroits du passage (Oracle_Hall_Wall : 10,8 m de long, 24 m de haut)
		constexpr double kOpenGateSideL = 5.2;    ///< face des piédroits (m de l'axe ; la baie fait 7,8 m)
		// --- Salle de l'Oracle (repère du rocher, m).
		//     v1.0.141 : salle de 100 m sous les portes, salle des Échos sous la facette est.
		//     v1.0.146 (décisions du propriétaire du 02/12/2026, BD-T3 p.6-7) : la salle passe à
		//     200 m de diamètre, son sol 12 m SOUS les portes ; depuis la porte SO, un couloir
		//     de cristal (niveau des portes) puis un grand escalier descendent dans la salle ; le
		//     bassin central est dix fois plus large (100 m). La salle des Échos quitte le
		//     rocher : carte instanciée « Intérieurs » (porte E -> exemplaire du groupe).
		//     La silhouette extérieure du rocher ne change pas.
		constexpr double kHallR = 100.0;     ///< salle de l'Oracle : cratère du relief (rayon)
		/// Playtest ORA-58 / ORA-61 (25/12/2026) — creux du relief 3 m plus large que la salle : le
		/// relief n'a qu'un point tous les ≈ 4,9 m, la pente du bord débordait de 1 à 2 m devant les
		/// parois sculptées (pointes de sable au pied des murs).
		constexpr double kHallCraterR = kHallR + 3.0;
		/// Playtest ORA-64 (25/12/2026) — relief sous le dallage des paliers (m sous le palier) et
		/// élargissement de l'entaille : le relief, au même niveau que le socle, le perçait de grands
		/// triangles blancs. Le socle (Oracle_Door_Podium) est désormais une pièce marchable.
		constexpr double kLandSink = 0.4;
		constexpr double kLandWiden = 3.5;
		constexpr double kHallWallR = 94.5;  ///< parois sculptées (Oracle_Hall_Wall, face au centre)
		constexpr int kHallPanels = 32;      ///< panneaux de paroi (et colonnes aux joints), 11,25° chacun
		constexpr double kHallVaultY = 32.0; ///< naissance de la voûte au-dessus du sol
		constexpr double kHallVaultSc = 1.95; ///< voûte (Oracle_Vault : 104 m -> 203 m, 46 m de flèche ; sommet
		                                      ///< ≈ 88 m au-dessus de la plaine, sous le sommet du rocher)
		constexpr double kHallDrop = 12.0;   ///< sol de la salle sous le palier des portes
		constexpr double kBasinR = 50.0;     ///< rayon du dais (ancien bassin central, 100 m de large)
		// --- Playtest du 13/12/2026 (ORA-17, ORA-19, ORA-32, ORA-42) : le bassin de 6 m sous le
		//     dais faisait onduler le dallage autour (pente du rebord échantillonnée tous les
		//     ≈ 5 m) : le sol finissait 0,5 à 1 m sous le bord du dais, infranchissable. Le sol
		//     de la salle est désormais PLAT jusqu'au trou ; seul le puits central est creusé,
		//     assez profond pour qu'une chute soit mortelle (FallDamage : mortelle dès ≈ 27 m)
		//     et sans fond coplanaire avec le mesh (le clignotement du fond venait de là).
		// --- Dais (playtest ORA-17 du 13/12/2026, BD-T1 p.3 cases 1-2) : disque de 100 m qui
		//     couvre le bassin, 0,25 m au-dessus du dallage (une petite marche franchissable),
		//     percé d'un trou de 20 m au fond duquel monte une petite fumée. 24 secteurs de 15°
		//     (Oracle_Hall_Dais_Sector) : leurs boîtes marchables font le sol du dais.
		constexpr double kDaisTopH = 0.25;   ///< dessus du dais au-dessus du dallage (≤ marche franchissable 0,3 m)
		constexpr int kDaisSectors = 24;     ///< secteurs de 15° (le mesh d'un secteur est centré sur +X)
		constexpr double kDaisHoleR = 10.0;  ///< trou central du dais (rayon)
		constexpr double kWellDepth = 60.0;  ///< puits : profondeur du fond du mesh sous le dallage (voir kBasinR)
		constexpr double kWellTerrainExtra = 4.0; ///< le relief descend encore 4 m sous le fond du mesh
		constexpr double kWellTerrainR = kDaisHoleR + 8.0; ///< creux du relief, sous le dais : aucun point du relief interpolé ne remonte dans le trou (heightmap ≈ 4,9 m)
		/// Arrivée des téléportations (OracleHallArrival) : sur le dallage, entre le dais (50 m) et
		/// le pied du grand escalier (76 m), sur l'axe de la porte SO.
		constexpr double kHallArrivalR = 62.0;
		constexpr double kCorrHalfW = 7.0;   ///< demi-largeur du couloir de cristal (porte SO ; 14 m : 3 points de heightmap)
		constexpr double kCorrWall = 6.0;    ///< roche gardée entre le fond du palier SO et le couloir
		constexpr double kGrandRun = 24.0;   ///< grand escalier : longueur (pente 1/2, 12 m de dénivelé)
		constexpr double kGrandHalfW = 6.0;  ///< grand escalier : demi-largeur (4 pièces de 3 m)
		constexpr int kEchoFacet = 0;        ///< porte E : entrée de l'exemplaire de la salle des Échos
		constexpr double kPondR = 618.0;     ///< bassins des pèlerins (hors emprise du camp)
		constexpr double kRingR = kOracleRoadStopM; ///< chemin de ronde au pied du rocher (rayon, m)
		constexpr double kAlleyR = 295.0;    ///< allée entre les deux anneaux de tentes
		constexpr double kPlainR = 650.0;    ///< plaine aplanie (rayon, m)
		constexpr double kBlendR = 1100.0;   ///< raccord avec le relief naturel
		constexpr double kCampR = 600.0;     ///< emprise du camp (marque urbaine : pas de végétation)
		constexpr int kMainFacet = 3;        ///< facette SO (angle 135° : ouest et sud) : « la » porte de la BD
		// --- v1.0.145 (arbitrage Q6 b du propriétaire, 27/11/2026, BD-T2 p.44 case 1) : forme
		// BD stricte. Le rocher devient un BLOC ARRONDI et irrégulier (aérolithe bleu), plus long
		// que haut (grand axe SE-NO, vu en travers depuis le chemin du sud-ouest), plus haut côté
		// SE ; seules DEUX portes restent visibles : la grande porte du SO (quête « L'Appel de
		// l'Oracle ») et la porte de l'E (salle des Échos : quête et raid). Les six autres
		// escaliers et portes sont retirés ; les dalles de cristal de la couronne aussi (rien sur
		// le rocher dans la BD) ; les menhirs sont épars dans la plaine autour du camp.
		// v1.0.146 (décision du propriétaire du 02/12/2026, BD-T2 p.44 case 1 : au moins quatre
		// escaliers sur une seule face ; lore v1.0.113 : huit escaliers blancs) : les HUIT
		// escaliers, paliers et grandes portes sont rétablis sur le bloc arrondi. Seules les
		// portes SO (salle de l'Oracle) et E (salle des Échos) ont un passage ; les six autres
		// restent closes.
		constexpr int kDoorFacetCount = 8;   ///< facettes à escalier, palier et porte (toutes)
		constexpr int kMenhirCount = 21;     ///< v1.0.146 : menhirs géants (≈ 40 m) parmi les tentes
		constexpr double kMenhirMinR = 235.0; ///< anneau des menhirs : du chemin de ronde…
		constexpr double kMenhirMaxR = 405.0; ///< … au bord extérieur de l'océan de tentes
		constexpr double kBoulderH = 100.0;  ///< hauteur moyenne du bloc au-dessus de la plaine
		constexpr double kBoulderHVar = 14.0; ///< surélévation côté SE (BD : bosse de droite)
		constexpr double kBoulderElong = 0.12; ///< allongement relatif du pied le long du grand axe
		constexpr double kBoulderLongA = 0.7853981633974483; ///< grand axe : SE (et NO), radians
		constexpr double kBoulderMaxR = kApothem * (1.0 + kBoulderElong) + 10.0; ///< pied le plus éloigné
		/// Vrai si la facette \p k (0..7) porte un escalier, un palier et une grande porte.
		inline bool IsDoorFacet(int k) { return k >= 0 && k < kDoorFacetCount; }

		// --- 12/12/2026 (décision du propriétaire) : cycle lunaire des huit portes. Chaque
		// porte porte une phase (médaillon lumineux au cœur de la rosace : modèles
		// Oracle_Door_Grand_Phase_<p> fermés et Oracle_Gate_Grand_Open_Phase_<p> ouverts,
		// decor_props.py, réutilisables pour l'entrée des raids) ;
		// lues autour du rocher, les huit forment un cycle complet : nouvelle lune au N,
		// pleine lune au S, croissance par l'est (NE premier croissant, E premier quartier,
		// SE gibbeuse croissante), décroissance par l'ouest (SO gibbeuse décroissante,
		// O dernier quartier, NO dernier croissant). Phases = les 8 phases astronomiques du
		// cycle moteur (src/shared/world/LunarCalendar.h).
		/// Phase lunaire (0 nouvelle lune … 4 pleine lune … 7 dernier croissant) de la porte
		/// de la facette \p k (0 = E, 2 = S, 4 = O, 6 = N).
		constexpr int OracleMoonPhase(int k) { return ((k + 2) % 8 + 8) % 8; }
		static_assert(OracleMoonPhase(6) == 0 && OracleMoonPhase(2) == 4 && OracleMoonPhase(0) == 2,
			"cycle lunaire de l'Oracle : N nouvelle lune, S pleine lune, E premier quartier");
		/// Nom du modèle de grande porte portant la phase de la facette \p k : \p base =
		/// "Oracle_Door_Grand" (fermée) ou "Oracle_Gate_Grand_Open" (ouverte).
		// Lumière de la porte de la phase du moment (12/12/2026, conditions lunaires) : avancée
		// devant la porte (m), hauteur au-dessus du pied de la porte (cœur de la rosace), portée
		// (m) et intensité.
		constexpr double kMoonLightS = 3.0;
		constexpr double kMoonLightH = 0.5 + 12.6 * 0.45;
		constexpr double kMoonLightR = 18.0;
		constexpr double kMoonLightI = 6.0;

		std::string OracleDoorMesh(const char* base, int k)
		{
			return std::string(base) + "_Phase_" + std::to_string(OracleMoonPhase(k));
		}

		double YawFacing(Vec2 f) { return std::atan2(-f.x, -f.z) * 180.0 / kPi; }   ///< axe -Z local vers f
		double YawAlong(Vec2 d) { return std::atan2(-d.z, d.x) * 180.0 / kPi; }     ///< axe X local vers d
		Vec2 Dir(double a) { return { std::cos(a), std::sin(a) }; }
		double Dot(Vec2 a, Vec2 b) { return a.x * b.x + a.z * b.z; }
		double Len(Vec2 a) { return std::hypot(a.x, a.z); }
		/// Normale extérieure de la facette k (k·45°, X = est, Z = sud : 0 = E, 2 = S, 4 = O, 6 = N).
		Vec2 FacetN(int k) { return Dir(k * kPi / 4.0); }
		/// Direction latérale de la facette k (normale tournée d'un quart de tour).
		Vec2 FacetT(int k) { const Vec2 n = FacetN(k); return { -n.z, n.x }; }

		/// Forme résolue du rocher : centre, altitude de la plaine, distance du pied du rocher le
		/// long de la normale de chaque facette (v1.0.145 : pied du bloc arrondi, BoulderFootR ;
		/// seules les facettes à porte s'en servent pour leur palier et leur escalier).
		struct OracleShape
		{
			Vec2 o;
			double plainY = 0.0;
			double r[8] = {};
		};

		/// v1.0.145 — distance du pied du bloc arrondi dans la direction \p a (radians, X = est,
		/// Z = sud) : ellipse douce allongée le long de kBoulderLongA, bosselée de deux
		/// harmoniques (contour irrégulier de la BD). Fonction pure, déterministe.
		double BoulderFootR(double a)
		{
			return kApothem * (1.0 + kBoulderElong * std::cos(2.0 * (a - kBoulderLongA)))
				+ 6.0 * std::sin(3.0 * a + 1.3) + 4.0 * std::sin(5.0 * a + 0.4);
		}

		/// v1.0.145 — hauteur du bloc arrondi en \p q (vecteur depuis le centre, m) au-dessus de
		/// la plaine : profil en dôme à flancs raides (1 − t⁴)^0,32 (t = distance / pied), plus
		/// haut côté SE, bosses douces sur le dessus (facettes et creux du dessin). Fonction pure.
		double BoulderH(Vec2 q)
		{
			const double d = Len(q);
			const double a = std::atan2(q.z, q.x);
			const double t = d / BoulderFootR(a);
			if (t >= 1.0) return 0.0;
			const double t4 = t * t * t * t;
			const double top = kBoulderH + kBoulderHVar * std::cos(a - kBoulderLongA) * Clamp(t * 1.6, 0.0, 1.0);
			const double lumps = 5.0 * std::sin(q.x / 37.0 + 0.7) * std::sin(q.z / 29.0 - 1.1) + 3.0 * std::sin((q.x + q.z) / 17.0);
			return std::max(0.0, top * std::pow(1.0 - t4, 0.32) + lumps * (1.0 - t4));
		}

		/// Sol de la salle de l'Oracle (m au-dessus de la plaine ; v1.0.146 : 12 m sous les portes).
		constexpr double HallFloorH() { return kDoorH - kHallDrop; }

		/// Relief du rocher en \p q (vecteur depuis le centre, m) : hauteur au-dessus de la plaine
		/// (bloc arrondi BoulderH depuis v1.0.145 — avant : octogone à parois planes et couronne à
		/// facettes —, paliers entaillés et rampes des escaliers des DEUX facettes à porte).
		/// \p paint reçoit 0 (plaine), 1 (roche de l'Oracle) ou 2 (escalier ou palier blanc).
		/// Fonction pure.
		double RockRelief(const OracleShape& S, Vec2 q, uint8_t& paint)
		{
			// v1.0.146 — salle de l'Oracle (cratère couvert par la voûte maillée), 12 m sous les
			// portes, bassin central ; couloir de cristal au niveau des portes depuis le fond du
			// palier SO, puis grand escalier qui descend dans la salle. Dallage : peinture 3 ;
			// marches : peinture 2. Le reste du rocher (dehors) est inchangé.
			{
				const Vec2 nSO = FacetN(kMainFacet);
				const double along = Dot(q, nSO), lat = std::fabs(Dot(q, FacetT(kMainFacet)));
				const double r = Len(q);
				const double corrEnd = S.r[kMainFacet] + kLandIn - kCorrWall;
				if (lat < kCorrHalfW && along >= kHallR - 1.0 && along <= corrEnd) { paint = 3; return kDoorH; }
				// 06/12/2026 — dégagement caché derrière les parois sculptées des flancs du couloir
				// (voir kNotchClear) : sans lui, les flancs lissés enterraient la porte intérieure.
				if (lat < kCorrHalfW + kNotchClear && along >= kHallR - 1.0 && along <= corrEnd) { paint = 1; return kDoorH; }
				if (r < kHallCraterR)
				{
					if (lat < kGrandHalfW && along > kHallR - kGrandRun)
					{
						paint = 2;
						// Playtest ORA-44 (14/12/2026) : la rampe du relief passait au-dessus des marches
						// (bande blanche lisse en travers de l'escalier) et ses flancs formaient une butte ;
						// elle reste 0,8 m sous la ligne des marches (posées dessus, solides), au moins
						// au niveau du dallage.
						return std::max(HallFloorH(), HallFloorH() + kHallDrop * Clamp((along - (kHallR - kGrandRun)) / kGrandRun, 0.0, 1.0) - 0.8);
					}
					paint = 3;
					// Playtest 13/12/2026 : sol plat, seul le puits central est creusé (voir kWellDepth).
					if (r < kWellTerrainR) return HallFloorH() - kWellDepth - kWellTerrainExtra;
					return HallFloorH();
				}
			}
			double h = BoulderH(q);
			paint = h > 0.3 ? 1 : 0;
			for (int k = 0; k < 8; ++k)
			{
				if (!IsDoorFacet(k)) continue;
				const double s = Dot(q, FacetN(k)) - S.r[k], l = std::fabs(Dot(q, FacetT(k)));
				if (l < kLandHalfW + kLandWiden && s >= kLandIn && s <= kLandOut) { paint = 2; return kDoorH - kLandSink; } // palier
				// Dégagement caché derrière la paroi du fond (voir kNotchClear).
				if (l < kLandHalfW && s >= kLandIn - kNotchClear && s < kLandIn) { paint = 1; return kDoorH; }
				if (s > kLandOut && s < kLandOut + kStairRun && l < kStairHalfW + 3.0)
				{
					double hr = kDoorH * (1.0 - (s - kLandOut) / kStairRun);
					if (l > kStairHalfW) hr *= (kStairHalfW + 3.0 - l) / 3.0; // flancs de la rampe
					if (hr > h) { h = hr; paint = l <= kStairHalfW + 0.5 ? 2 : 1; }
				}
			}
			return h;
		}

		/// Hauteur de la rampe de l'escalier (m au-dessus de la plaine) à l'abscisse \p s.
		double RampH(double s) { return kDoorH * (1.0 - (s - kLandOut) / kStairRun); }

		/// Pose un décor de meshes/props/ (\p y : décalage vertical au-dessus du sol, \p tilt :
		/// rotation autour de l'axe X local, levant le bout -Z). Effet de bord : w.scatter.
		void Prop(World& w, const char* mesh, Vec2 p, double yaw, double scale, uint8_t flags, uint8_t cull,
			double collisionR = 0.0, double y = 0.0, double tilt = 0.0)
		{
			toolbox::PlaceProp(w, mesh, p, yaw, scale, flags, cull, collisionR, y, tilt); // boîte à outils
		}

		/// Bannière unie sur mât (playtest ORA-01, 12/12/2026) : \p mesh (Banner_Standing_*)
		/// plantée au sol en \p p, étoffe face à \p facing. Solide (poteau, rayon 0,15 m) ;
		/// réserve 0,7 m autour pour que les tentes posées ensuite ne la traversent pas.
		/// Effet de bord : w.scatter, occupation.
		void StandingBanner(World& w, const char* mesh, Vec2 p, Vec2 facing)
		{
			Prop(w, mesh, p, YawFacing(facing), 1.0, kSolid, 1, 0.15);
			w.Occupy(p, 0.7);
		}

		/// Bannière de service sur mât (playtest ORA-02, 12/12/2026 : pictogramme du service
		/// \p svc peint sur l'étoffe, nom localisé au survol) : Banner_Service_<svc> en \p p,
		/// étoffe face à \p facing. Effet de bord : w.scatter, occupation.
		void ServiceBanner(World& w, const std::string& svc, Vec2 p, Vec2 facing)
		{
			const std::string mesh = "Banner_Service_" + svc;
			StandingBanner(w, mesh.c_str(), p, facing);
		}

		/// Vortex de portail (06/12/2026) : repère visuel d'une entrée de quête ou de raid, ou de
		/// la sortie d'une quête non terminée, posé sur le déclencheur du passage (\p p, sol à
		/// \p groundY), disque face à \p facing. Rayon = celui du déclencheur (on y entre en
		/// marchant). \p quests : mêmes conditions que le passage (vide = toujours vif).
		/// Effet de bord : w.vortices.
		void Vortex(World& w, Vec2 p, double groundY, Vec2 facing, VortexDef::Kind kind,
			std::vector<std::string> quests, double radiusM = 2.5)
		{
			toolbox::PlaceVortex(w, p, groundY, facing, kind, std::move(quests), radiusM); // boîte à outils
		}

		/// Décalage vertical à écrire dans scatter.bin pour qu'un décor ait son PIVOT à \p yPivot
		/// mètres au-dessus du sol (correction du 02/12/2026, tentes « en lévitation » : le client
		/// pose le point le plus BAS du mesh orienté sur le sol, puis ajoute yOffset). Le calcul
		/// vit dans la boîte à outils (toolbox::PivotYOffset, Toolbox.h).
		double PivotYOffset(const World& w, const char* mesh, double tiltDeg, double scale, double yPivot)
		{
			return toolbox::PivotYOffset(w, mesh, tiltDeg, scale, yPivot);
		}

		/// Lumière ponctuelle (\p type « streetlamp » : fixe ; « torch » : flamme), \p y absolu.
		/// Effet de bord : w.pointLights.
		void Light(World& w, const std::string& id, Vec2 p, double y, double radius, double intensity,
			double r, double g, double b, const char* type = "streetlamp")
		{
			toolbox::PlaceLight(w, id, p, y, radius, intensity, r, g, b, type); // boîte à outils
		}
		/// Bleu froid de la roche de l'Oracle (« colossale muraille bleue la nuit »).
		void BlueLight(World& w, const std::string& id, Vec2 p, double y, double radius, double intensity)
		{
			Light(w, id, p, y, radius, intensity, 0.32, 0.55, 1.0);
		}

		/// Playtest ORA-59 (25/12/2026, « deux grandes toiles grises flottantes ») — l'auberge, les
		/// tentes des devins et celles qui encadrent la grande porte étaient assemblées de panneaux de
		/// toit inclinés (Overhang_Roof_Plaster) : de près, des pans gris disjoints en l'air ; de loin,
		/// la silhouette d'un toit de tuiles couché. Elles sont désormais des tentes modélisées.
		///
		/// Tente longue (Tent_Pilgrim_Long_1, faîtage selon \p u, entrée côté -u) de \p halfLen m de
		/// demi-longueur, centrée en \p t. Effet de bord : w.scatter. \return point d'entrée, 1,2 m
		/// devant la toile.
		Vec2 LongTent(World& w, Vec2 t, Vec2 u, double halfLen)
		{
			const double sc = halfLen / 4.82; // demi-longueur du mesh à l'échelle 1 (glTF)
			Prop(w, "Tent_Pilgrim_Long_1", t, YawAlong(u), sc, kSolid, 0, 2.34 * sc * 0.95);
			return t - u * (halfLen + 1.2);
		}

		/// Grand pavillon rond (\p mesh : Tent_Striped_1, Tent_Pavilion_1…) de \p halfBase m de rayon,
		/// orienté par \p yaw0 (radians). \return hauteur de la pointe (m). Effet de bord : w.scatter.
		double GreatPavilion(World& w, const char* mesh, Vec2 t, double yaw0, double halfBase)
		{
			const double sc = halfBase / 3.0; // rayon des pavillons à l'échelle 1 : 3,0 m ; pointe à 4,4 m
			Prop(w, mesh, t, yaw0 * 180.0 / kPi, sc, kSolid, 0, halfBase * 0.92);
			return 4.4 * sc;
		}

		/// Étal (Stall_Empty, ou charrette Stall_Cart_Empty si \p cart) dont le comptoir regarde
		/// \p f. Effet de bord : w.scatter, occupation. \return place du marchand devant l'étal.
		Vec2 Stall(World& w, Vec2 p, Vec2 f, bool cart)
		{
			Prop(w, cart ? "Stall_Cart_Empty" : "Stall_Empty", p, YawFacing(f * -1.0), 1.0, kSolid, 0, 1.0);
			w.OccupyRect(p, cart ? 2.3 : 1.2, 0.9, YawFacing(f));
			return p + f * 1.6;
		}

		/// Distance (m) au bord de la chaussée la plus proche en \p p (1e9 hors grille).
		double RoadGap(const World& w, Vec2 p)
		{
			const int i = w.roadDist.IndexX(p.x), j = w.roadDist.IndexZ(p.z);
			return w.roadDist.InBounds(i, j) ? w.roadDist.At(i, j) : 1e9;
		}

		/// Inscrit une chaussée dans w.roadDist (distance au bord, comme FlattenRoads), sans
		/// toucher au relief. Effet de bord : w.roadDist.
		void StampRoad(World& w, const Road& r)
		{
			const double half = r.widthM * 0.5, reach = half + 9.0;
			for (size_t k = 0; k + 1 < r.points.size(); ++k)
			{
				const Vec2 a = r.points[k], b = r.points[k + 1];
				const int i0 = std::max(0, w.roadDist.IndexX(std::min(a.x, b.x) - reach)), i1 = std::min(w.roadDist.width - 1, w.roadDist.IndexX(std::max(a.x, b.x) + reach));
				const int j0 = std::max(0, w.roadDist.IndexZ(std::min(a.z, b.z) - reach)), j1 = std::min(w.roadDist.height - 1, w.roadDist.IndexZ(std::max(a.z, b.z) + reach));
				for (int j = j0; j <= j1; ++j)
					for (int i = i0; i <= i1; ++i)
					{
						const float d = static_cast<float>(DistPointSegment({ w.roadDist.WorldX(i), w.roadDist.WorldZ(j) }, a, b) - half);
						w.roadDist.At(i, j) = std::min(w.roadDist.At(i, j), d);
					}
			}
		}

		/// Sculpte la plaine et le rocher dans la heightmap (rayon kPlainR, raccord jusqu'à
		/// kBlendR), peint la roche et les escaliers (w.paint, lu par le splat) et marque
		/// l'emprise du camp (w.urban = 1 : pas de végétation). Effet de bord : w.height,
		/// w.paint, w.urban.
		void ShapeTerrain(World& w, const OracleShape& S)
		{
			if (w.paint.data.empty())
				w.paint.Init(w.height.width, w.height.height, w.height.originX, w.height.originZ, w.height.step, uint8_t(0));
			const int i0 = std::max(0, w.height.IndexX(S.o.x - kBlendR)), i1 = std::min(w.height.width - 1, w.height.IndexX(S.o.x + kBlendR));
			const int j0 = std::max(0, w.height.IndexZ(S.o.z - kBlendR)), j1 = std::min(w.height.height - 1, w.height.IndexZ(S.o.z + kBlendR));
			for (int j = j0; j <= j1; ++j)
				for (int i = i0; i <= i1; ++i)
				{
					const Vec2 q{ w.height.WorldX(i) - S.o.x, w.height.WorldZ(j) - S.o.z };
					const double d = Len(q);
					if (d >= kBlendR) continue;
					double& h = w.height.At(i, j);
					if (d < kPlainR)
					{
						uint8_t paint = 0;
						h = S.plainY + RockRelief(S, q, paint);
						w.paint.At(i, j) = paint;
					}
					else
						h = Lerp(S.plainY, h, SmoothStep(kPlainR, kBlendR, d));
					if (d < kCampR && w.urban.InBounds(i, j) && w.urban.At(i, j) == 0) w.urban.At(i, j) = 1;
				}
		}

		/// Coupe les routes au chemin de ronde (rayon \p cutR) : les points intérieurs sont
		/// retirés, une route qui traversait devient deux tronçons, chacun terminé par un point
		/// exactement sur le cercle ; profils recalés sur la plaine. Les distances à la chaussée
		/// sont effacées à l'intérieur du cercle. Effet de bord : w.roads, w.roadDist.
		/// \return angles (radians) des points de raccord sur le cercle (sorties du camp).
		std::vector<double> CutRoads(World& w, const OracleShape& S, double cutR)
		{
			std::vector<double> exits;
			std::vector<Road> out;
			for (Road& r : w.roads)
			{
				bool inside = false;
				for (const Vec2& p : r.points) inside = inside || Len(p - S.o) < cutR;
				if (!inside) { out.push_back(std::move(r)); continue; }
				const size_t n = r.points.size();
				size_t k = 0;
				while (k < n)
				{
					while (k < n && Len(r.points[k] - S.o) < cutR) ++k;
					const size_t a = k;
					while (k < n && Len(r.points[k] - S.o) >= cutR) ++k;
					const size_t b = k; // [a, b) dehors
					if (b - a < 2) continue;
					Road piece = r;
					piece.points.assign(r.points.begin() + static_cast<long>(a), r.points.begin() + static_cast<long>(b));
					piece.profileY.assign(r.profileY.begin() + static_cast<long>(a), r.profileY.begin() + static_cast<long>(b));
					// Raccord exact sur le cercle (côté où la route entrait dans le camp).
					auto junction = [&](size_t outIdx, size_t inIdx) {
						const Vec2 po = r.points[outIdx], pi = r.points[inIdx];
						const double dOut = Len(po - S.o), dIn = Len(pi - S.o);
						const double t = (dOut - cutR) / std::max(1e-6, dOut - dIn);
						return po + (pi - po) * t;
					};
					if (a > 0)
					{
						const Vec2 j = junction(a, a - 1);
						piece.points.insert(piece.points.begin(), j);
						piece.profileY.insert(piece.profileY.begin(), S.plainY);
						exits.push_back(std::atan2(j.z - S.o.z, j.x - S.o.x));
					}
					if (b < n)
					{
						const Vec2 j = junction(b - 1, b);
						piece.points.push_back(j);
						piece.profileY.push_back(S.plainY);
						exits.push_back(std::atan2(j.z - S.o.z, j.x - S.o.x));
					}
					for (size_t q = 0; q < piece.points.size(); ++q)
						if (Len(piece.points[q] - S.o) < kBlendR) piece.profileY[q] = w.HeightAt(piece.points[q]);
					out.push_back(std::move(piece));
				}
			}
			w.roads = std::move(out);
			// Plus de chaussée sur le rocher ni au pied (le chemin de ronde est réinscrit ensuite).
			const int i0 = std::max(0, w.roadDist.IndexX(S.o.x - cutR)), i1 = std::min(w.roadDist.width - 1, w.roadDist.IndexX(S.o.x + cutR));
			const int j0 = std::max(0, w.roadDist.IndexZ(S.o.z - cutR)), j1 = std::min(w.roadDist.height - 1, w.roadDist.IndexZ(S.o.z + cutR));
			for (int j = j0; j <= j1; ++j)
				for (int i = i0; i <= i1; ++i)
					if (std::hypot(w.roadDist.WorldX(i) - S.o.x, w.roadDist.WorldZ(j) - S.o.z) < cutR - 1.0) w.roadDist.At(i, j) = 1e9f;
			return exits;
		}

		/// Graphe de déplacement des PNJ (copie locale des aides de Settlements.cpp).
		int AddNode(SettlementLayout& L, Vec2 p) { L.nodes.push_back({ p, {} }); return static_cast<int>(L.nodes.size()) - 1; }
		void Link(SettlementLayout& L, int a, int b)
		{
			if (a == b || a < 0 || b < 0) return;
			auto& la = L.nodes[static_cast<size_t>(a)].links;
			if (std::find(la.begin(), la.end(), b) == la.end()) la.push_back(b);
			auto& lb = L.nodes[static_cast<size_t>(b)].links;
			if (std::find(lb.begin(), lb.end(), a) == lb.end()) lb.push_back(a);
		}
		/// Noeud le plus proche de \p p parmi \p ids (-1 si vide).
		int NearestOf(const SettlementLayout& L, const std::vector<int>& ids, Vec2 p)
		{
			int best = -1; double bd = 1e18;
			for (int id : ids)
			{
				const double d = Len(L.nodes[static_cast<size_t>(id)].p - p);
				if (d < bd) { bd = d; best = id; }
			}
			return best;
		}
		/// Chaîne de noeuds tous les ~9 m le long de \p pts, reliée à \p from. \return dernier noeud.
		int Chain(SettlementLayout& L, const std::vector<Vec2>& pts, int from)
		{
			int prev = from;
			for (const Vec2& p : ResamplePolyline(pts, 9.0))
			{
				if (prev >= 0 && Len(L.nodes[static_cast<size_t>(prev)].p - p) < 4.0) continue;
				const int id = AddNode(L, p);
				Link(L, prev, id);
				prev = id;
			}
			return prev;
		}
	}

	void BuildOracleCamp(World& w, CityDef& c, SettlementLayout& L)
	{
		Rng rng(Hash(w.master.seed, HashString(c.id.c_str()), 1136));
		OracleShape S;
		S.o = c.center;
		S.plainY = c.plateauY;
		// v1.0.145 : pied du bloc arrondi dans l'axe de chaque facette (paliers et escaliers des
		// facettes à porte). Le tirage d'avant est conservé pour ne pas décaler la suite du
		// générateur aléatoire (tentes, menhirs…).
		for (int k = 0; k < 8; ++k) { (void)rng.Range(-7.0, 7.0); S.r[k] = BoulderFootR(k * kPi / 4.0); }
		const double aMain = kMainFacet * kPi / 4.0;
		const Vec2 o = S.o;

		// --- 1. Plaine, rocher, escaliers (terrain), puis routes arrêtées au pied du rocher.
		ShapeTerrain(w, S);
		std::vector<double> exits = CutRoads(w, S, kRingR);
		// Chemin de ronde et chemin d'arrivée du sud-ouest (sentiers locaux, sans voyageurs).
		Road ring;
		ring.fromId = ring.toId = c.id; ring.widthM = 4.0; ring.path = true;
		const int ringPts = static_cast<int>(std::lround(2.0 * kPi * kRingR / 4.0));
		for (int k = 0; k <= ringPts; ++k) { ring.points.push_back(o + Dir(k * 2.0 * kPi / ringPts) * kRingR); ring.profileY.push_back(S.plainY); }
		Road sw;
		sw.fromId = c.id; sw.widthM = 4.0; sw.path = true;
		const Vec2 swDir = Dir(aMain), swSide{ -swDir.z, swDir.x };
		auto swAt = [&](double along) { // axe du chemin (légèrement sinueux au-delà des échoppes)
			const double wob = along > 420.0 ? 22.0 * std::sin((along - 420.0) / 140.0) : 0.0;
			return o + swDir * (kRingR + along) + swSide * wob;
		};
		for (double a = 0.0; a <= 860.0; a += 4.0) { sw.points.push_back(swAt(a)); sw.profileY.push_back(w.HeightAt(swAt(a))); }
		StampRoad(w, ring);
		StampRoad(w, sw);
		w.roads.push_back(ring);
		w.roads.push_back(sw);
		exits.push_back(aMain);
		// Rocher et pied d'escaliers réservés (pas de végétation, pas de tente).
		// Playtest ORA-65 (25/12/2026, « large bande de sable vide entre le rocher et les tentes ») :
		// l'emprise suit le pied réel du rocher (+ 3 m) au lieu d'un cercle, pour que les tentes
		// viennent buter contre lui comme dans la BD (T3 p.5).
		for (double qx = -kBoulderMaxR - 4.0; qx <= kBoulderMaxR + 4.0; qx += 1.5)
			for (double qz = -kBoulderMaxR - 4.0; qz <= kBoulderMaxR + 4.0; qz += 1.5)
				if (std::hypot(qx, qz) < BoulderFootR(std::atan2(qz, qx)) + 3.0) w.Occupy(o + Vec2{ qx, qz }, 1.1);
		for (int k = 0; k < 8; ++k)
			if (IsDoorFacet(k))
				w.OccupyRect(o + FacetN(k) * (S.r[k] + 24.0), kLandHalfW + 1.0, 28.0, YawFacing(FacetN(k)));

		// --- 7. Escaliers blancs et grandes portes (v1.0.141 : escaliers de 6 m, socle de brique
		//     rouge sombre, grande porte peinte au fond de l'entaille ; T2-P046). v1.0.145 : deux
		//     seulement ; v1.0.146 : les huit à nouveau (IsDoorFacet).
		for (int k = 0; k < 8; ++k)
		{
			if (!IsDoorFacet(k)) continue;
			const Vec2 n = FacetN(k), t = FacetT(k);
			const double stairYaw = YawFacing(n * -1.0); // l'escalier monte vers -Z local
			for (int i = 0; i < 15; ++i)
			{
				const double s = kLandOut + 1.5 + 3.0 * i;
				for (int col = -1; col <= 1; col += 2)
				{
					const Vec2 p = o + n * (S.r[k] + s) + t * (col * 1.5);
					Prop(w, "Stairs_Exterior_Straight", p, stairYaw, 1.5, kStairFlags, 0, 0.0,
						PivotYOffset(w, "Stairs_Exterior_Straight", 0.0, 1.5, S.plainY + RampH(s) - 0.75 - w.HeightAt(p)));
				}
			}
			// Socle marchable (25/12/2026, ORA-64 : boîte du catalogue de pièces ; avant, sans
			// collision, on marchait sur le relief qui le perçait). Playtest ORA-29 (13/12/2026,
			// « le bas de la porte n'est pas aligné avec le palier ») : dessus du socle AU NIVEAU
			// du palier (avant : 0,2 m au-dessus) et porte posée sur ce même niveau.
			const Vec2 podium = o + n * (S.r[k] + kPodiumS);
			Prop(w, "Oracle_Door_Podium", podium, YawFacing(n), 1.0, kStairFlags, 0, 0.0, S.plainY + kDoorH - 1.2 - w.HeightAt(podium));
			// Grande porte (face peinte vers l'extérieur), dos contre la paroi de cristal.
			const Vec2 door = o + n * (S.r[k] + kDoorS);
			const Vec2 back = o + n * (S.r[k] + kBackWallS);
			if (k == kMainFacet)
			{
				// 09/12/2026 (décision du propriétaire) — la porte sud-ouest mène à la salle de
				// l'Oracle, qui n'est ni une quête ni un raid : elle est OUVERTE et se franchit à
				// pied (plus de vortex ni de téléportation). Vantaux rabattus vers l'intérieur ;
				// collision des seuls jambages et vantaux (catalogue de pièces).
				const Vec2 gate = o + n * (S.r[k] + kDoorS - kOpenGateFrameOff);
				Prop(w, OracleDoorMesh("Oracle_Gate_Grand_Open", k).c_str(), gate, YawFacing(n), 1.0,
					static_cast<uint8_t>(kSolid | kPiece), 0, 0.0,
					S.plainY + kDoorH + 0.05 - w.HeightAt(gate));
				// La paroi du fond ne ferme plus que le dessus du linteau (sans collision : hors
				// d'atteinte) ; le dégagement caché (kNotchClear) devient le passage vers le couloir.
				Prop(w, "Oracle_Hall_Wall", back, YawFacing(n), kBackWallSc, 0, 0, 0.0,
					S.plainY + kDoorH + 14.4 - w.HeightAt(back));
				// Piédroits : ferment les côtés du passage entre la porte et le couloir.
				for (int side = -1; side <= 1; side += 2)
				{
					const Vec2 wp = o + n * (S.r[k] + kDoorS - 0.6 - 5.4 * (kOpenGateSideSc / 0.6))
						+ t * (side * (kOpenGateSideL + 1.84 * kOpenGateSideSc));
					Prop(w, "Oracle_Hall_Wall", wp, YawFacing(t * static_cast<double>(-side)), kOpenGateSideSc,
						static_cast<uint8_t>(kSolid | kPiece), 0, 0.0, S.plainY + kDoorH - w.HeightAt(wp));
				}
			}
			else
			{
				// 12/12/2026 — porte portant sa phase de lune (cycle lunaire des huit portes).
				Prop(w, OracleDoorMesh("Oracle_Door_Grand", k).c_str(), door, YawFacing(n), 1.0, kSolid, 0, 4.6,
					S.plainY + kDoorH - w.HeightAt(door)); // ORA-29 : seuil au niveau du palier
				// Paroi sculptée du fond de l'entaille, contre le dos de la porte (06/12/2026, kNotchClear).
				Prop(w, "Oracle_Hall_Wall", back, YawFacing(n), kBackWallSc, static_cast<uint8_t>(kSolid | kPiece), 0, 0.0,
					S.plainY + kDoorH - w.HeightAt(back));
			}
			// Amas de cristaux de part et d'autre de la porte, lueur bleue du palier.
			for (int side = -1; side <= 1; side += 2)
			{
				const Vec2 cp = o + n * (S.r[k] + kDoorS + 0.5) + t * (side * 8.2);
				Prop(w, (k + side) % 2 ? "Oracle_Crystal_Cluster_1" : "Oracle_Crystal_Cluster_2", cp, rng.Range(0.0, 360.0), 1.0,
					kSolid, 0, kCrystalAutoR, S.plainY + kDoorH - 0.2 - w.HeightAt(cp));
			}
			BlueLight(w, c.id + "_porte_" + std::to_string(k), o + n * (S.r[k] - 2.0), S.plainY + kDoorH + 6.0, 30.0, 4.0);
			// Conditions lunaires (décision du propriétaire du 12/12/2026) : la porte de la phase
			// du moment brille davantage — lumière de lune froide devant le médaillon, allumée par
			// le client pendant cette seule phase (lunar_phase, fondu de 60 s).
			Light(w, c.id + "_lune_" + std::to_string(k), door + n * kMoonLightS, S.plainY + kDoorH + 0.2 + kMoonLightH,
				kMoonLightR, kMoonLightI, 0.82, 0.9, 1.0);
			w.pointLights.back().lunarPhase = OracleMoonPhase(k);
		}
		// Lueur bleue des flancs et du sommet : la muraille bleue de nuit (pied du bloc arrondi).
		for (int k = 0; k < 8; ++k)
		{
			const double a = (k + 0.5) * kPi / 4.0;
			BlueLight(w, c.id + "_flanc_" + std::to_string(k), o + Dir(a) * (BoulderFootR(a) + 22.0), S.plainY + 38.0, 130.0, 2.4);
		}
		BlueLight(w, c.id + "_couronne", o, S.plainY + kBoulderH + kBoulderHVar + 25.0, 200.0, 3.0);
		// v1.0.145 (BD-T2 p.44 case 1) : plus de dalles de cristal sur le rocher ni à son pied ;
		// il reste les éboulis au pied (gros rochers). Les tirages aléatoires d'avant sont
		// conservés (même ordre) pour ne pas déplacer le reste du camp.
		static const char* kRocks[] = { "Rock_Medium_1", "Rock_Medium_2", "Rock_Medium_3" };
		for (int k = 0; k < 8; ++k)
		{
			(void)rng.Range(-0.15, 0.15); (void)rng.Range(0.0, 360.0); (void)rng.Range(0.8, 1.1);
			for (int q = 0; q < 2; ++q) { (void)rng.Range(95.0, 120.0); (void)rng.Range(0.0, 360.0); (void)rng.Range(0.7, 1.0); }
			for (int side = -1; side <= 1; side += 2)
				for (int q = 0; q < 2; ++q)
				{
					(void)rng.Range(-1.0, 2.0); (void)rng.Range(-3.0, 3.0); (void)rng.Range(0.0, 360.0); (void)rng.Range(0.6, 0.95);
				}
			for (int q = 0; q < 2; ++q)
			{
				const double b = (k + 0.5) * kPi / 4.0 + (q ? 0.12 : -0.12) + rng.Range(-0.04, 0.04);
				const Vec2 f = o + Dir(b) * (BoulderFootR(b) + rng.Range(4.0, 12.0));
				Prop(w, kRocks[(k + q) % 3], f, rng.Range(0.0, 360.0), rng.Range(2.2, 3.6), kSolid, 0, 3.0, -0.4);
				w.Occupy(f, 4.0); // ORA-65 : les tentes contournent les éboulis
			}
		}

		// --- 5. Tentes pyramidales au pied du rocher (l'une, près de la grande porte, est le temple).
		//     v1.0.145 (BD-T2 p.44 case 1) : les deux qui encadrent la grande porte du SO sont
		//     GRANDES (≈ 17-21 m de haut, un quart de la hauteur du rocher, comme dans la BD) et
		//     portent un fanion à la pointe ; les trois autres restent des tentes de 6-7 m.
		{
			static const int kGaps[5] = { 3, 0, 2, 5, 6 }; // directions (k + 0,5)·45° entre les portes
			for (int g = 0; g < 5; ++g)
			{
				const double a = (kGaps[g] + 0.5) * kPi / 4.0;
				const Vec2 p = o + Dir(a) * 190.0;
				const bool big = kGaps[g] == 2 || kGaps[g] == 3; // de part et d'autre du SO (135°)
				const double ts = big ? (g == 0 ? 12.0 : 10.0) : 3.4;
				// ORA-59 : pavillons modélisés (temple rayé, l'autre blanc ; petits bleus et verts).
				static const char* kGreat[5] = { "Tent_Striped_1", "Tent_Round_Blue_1", "Tent_Pavilion_1", "Tent_Round_Green_1", "Tent_Round_Blue_1" };
				const double tip = GreatPavilion(w, kGreat[g], p, a + kPi / 4.0, big ? ts : 5.0);
				w.Occupy(p, big ? ts * 1.1 : 5.5);
				if (big) // fanion blanc à la pointe
					Prop(w, "Pennant_Pole_1", p, rng.Range(0.0, 360.0), 1.0, 0, 0, 0.0, tip - 0.3);
				if (g == 0) // temple : autel et cierges devant l'entrée (côté chemin de ronde)
				{
					const Vec2 out = Dir(a);
					// Playtest ORA-02 : bannière du temple sur mât, devant la tente, hors de son emprise.
					ServiceBanner(w, "temple", p + out * (ts * 1.1 + 2.0) + Vec2{ -out.z, out.x } * 4.0, out);
					// Autel devant l'entrée (le pavillon est plein).
					Prop(w, "Table_Large", p + out * (ts + 1.8), YawFacing(out), 1.0, kSolid, 1, 1.2);
					Prop(w, "Chalice", p + out * (ts + 1.8), 0.0, 1.0, 0, 2, 0.0, 0.81);
					for (int side = -1; side <= 1; side += 2)
						Prop(w, "CandleStick_Stand", p + out * (ts + 1.6) + Vec2{ -out.z, out.x } * (side * 2.2), 0.0, 1.2, 0, 1);
				}
			}
		}

		// --- Graphe des PNJ : parvis de la grande porte (noeud 0), chemin de ronde, escaliers.
		const Vec2 parvis = o + swDir * kRingR;
		AddNode(L, parvis);
		for (int k = 0; k < 8; ++k)
		{
			const int id = AddNode(L, parvis + Dir(k * kPi / 4.0 + 0.2) * 8.0);
			L.plazaRing.push_back(id);
			Link(L, 0, id);
		}
		for (size_t k = 0; k < L.plazaRing.size(); ++k) Link(L, L.plazaRing[k], L.plazaRing[(k + 1) % L.plazaRing.size()]);
		std::vector<int> ringIds;
		const int ringNodes = static_cast<int>(std::lround(2.0 * kPi * kRingR / 9.0));
		for (int k = 0; k < ringNodes; ++k) ringIds.push_back(AddNode(L, o + Dir(k * 2.0 * kPi / ringNodes) * kRingR));
		for (size_t k = 0; k < ringIds.size(); ++k) Link(L, ringIds[k], ringIds[(k + 1) % ringIds.size()]);
		for (int id : L.plazaRing) Link(L, id, NearestOf(L, ringIds, L.nodes[static_cast<size_t>(id)].p));
		for (int k = 0; k < 8; ++k) // pèlerins montant aux portes
		{
			if (!IsDoorFacet(k)) continue;
			const Vec2 n = FacetN(k);
			const int foot = NearestOf(L, ringIds, o + n * kRingR);
			Chain(L, { L.nodes[static_cast<size_t>(foot)].p, o + n * (S.r[k] + kLandOut + kStairRun + 2.0), o + n * (S.r[k] + 1.0) }, foot);
		}
		// Allée entre les anneaux de tentes, reliée au chemin de ronde par huit traverses.
		std::vector<int> alleyIds;
		const int alleyNodes = static_cast<int>(std::lround(2.0 * kPi * kAlleyR / 9.0));
		for (int k = 0; k < alleyNodes; ++k) alleyIds.push_back(AddNode(L, o + Dir(k * 2.0 * kPi / alleyNodes) * kAlleyR));
		for (size_t k = 0; k < alleyIds.size(); ++k) Link(L, alleyIds[k], alleyIds[(k + 1) % alleyIds.size()]);
		Road alley; // marque l'allée dans la carte des chaussées (tentes écartées) sans l'ajouter aux routes
		alley.widthM = 3.0;
		for (int k = 0; k <= alleyNodes; ++k) alley.points.push_back(o + Dir(k * 2.0 * kPi / alleyNodes) * kAlleyR);
		StampRoad(w, alley);
		for (int k = 0; k < 8; ++k)
		{
			const double a = (k + 0.5) * kPi / 4.0;
			const int from = NearestOf(L, ringIds, o + Dir(a) * kRingR);
			const int last = Chain(L, { L.nodes[static_cast<size_t>(from)].p, o + Dir(a) * kAlleyR }, from);
			Link(L, last, NearestOf(L, alleyIds, o + Dir(a) * kAlleyR));
			Road cross;
			cross.widthM = 3.0;
			cross.points = { o + Dir(a) * kRingR, o + Dir(a) * kAlleyR };
			StampRoad(w, cross);
		}
		// Routes arrivant au camp : noeuds jusqu'à la sortie de l'océan de tentes.
		for (const Road& r : w.roads)
		{
			if (r.path && r.fromId == c.id) continue; // chemin de ronde, chemin du sud-ouest
			std::vector<Vec2> pts;
			bool fromRing = false;
			if (!r.points.empty() && std::fabs(Len(r.points.front() - o) - kRingR) < 1.0) { fromRing = true; for (const Vec2& p : r.points) { if (Len(p - o) > 380.0) break; pts.push_back(p); } }
			else if (!r.points.empty() && std::fabs(Len(r.points.back() - o) - kRingR) < 1.0) { fromRing = true; for (size_t q = r.points.size(); q-- > 0;) { if (Len(r.points[q] - o) > 380.0) break; pts.push_back(r.points[q]); } }
			if (!fromRing || pts.size() < 2) continue;
			const int from = NearestOf(L, ringIds, pts.front());
			int prev = from;
			for (const Vec2& p : ResamplePolyline(pts, 9.0))
			{
				const int id = AddNode(L, p);
				Link(L, prev, id);
				if (std::fabs(Len(p - o) - kAlleyR) < 6.0) Link(L, id, NearestOf(L, alleyIds, p));
				prev = id;
			}
		}

		// --- 9. Services, autour du parvis de la grande porte (SO), hors du chemin des échoppes.
		// Auberge de Tormar Belrade : grand pavillon (3 paires de toiles), entrée vers le rocher.
		{
			const double a = aMain + 0.085;
			const Vec2 u = Dir(a), p = o + u * 236.0;
			// v1.0.141 : pavillon agrandi (faîte à ≈ 4 m : retour du 25/11/2026, tentes trop basses).
			L.innDoor = LongTent(w, p, u, 10.2);
			w.OccupyRect(p, 5.0, 11.0, YawFacing(u));
			const Vec2 side{ -u.z, u.x };
			Prop(w, "Table_Large", L.innDoor + side * 3.4 + u * 0.6, YawFacing(side), 1.0, kSolid, 1, 1.2);
			Prop(w, "Bench", L.innDoor + side * 3.4 - u * 0.4, YawFacing(u), 1.0, kSolid, 1, 0.5);
			Prop(w, "Bench", L.innDoor + side * 3.4 + u * 1.6, YawFacing(u * -1.0), 1.0, kSolid, 1, 0.5);
			Prop(w, "Mug", L.innDoor + side * 3.6 + u * 0.6, 0.0, 1.0, 0, 2, 0.0, 0.81);
			Prop(w, "Barrel", L.innDoor - side * 2.6 + u * 1.0, 0.0, 1.0, kSolid, 1, 0.4);
			Prop(w, "Barrel", L.innDoor - side * 3.4 + u * 1.8, 40.0, 1.0, kSolid, 1, 0.4);
			Prop(w, "Cauldron", p - side * 5.0, 0.0, 1.3, kSolid, 1, 0.7);
			// Playtest ORA-01/02 (12/12/2026) : bannière de service sur mât, plantée au sol à côté
			// de l'entrée (côté chemin de ronde), pictogramme face aux arrivants ; remplace la
			// bannière murale qui flottait à 4,2 m sans support.
			ServiceBanner(w, "auberge", L.innDoor - u * 2.2 - side * 5.2, u * -1.0);
			Prop(w, "Torch_Metal", L.innDoor + side * 1.6, YawFacing(u), 1.0, 0, 1, 0.0, 1.4);
			Light(w, c.id + "_auberge", L.innDoor + side * 1.6, S.plainY + 1.9, 9.0, 1.8, 1.0, 0.55, 0.18, "torch");
			w.Occupy(L.innDoor + side * 3.4, 2.2);
		}
		// Potions, armes, armures : étals face au chemin de ronde.
		{
			struct Goods { const char* a; const char* b; const char* c2; bool cart; };
			static const Goods kGoods[3] = {
				{ "Shelf_Small_Bottles", "Potion_1", "Cauldron", false },  // potions (Gilaude Valcombe)
				{ "Sword_Bronze", "Shield_Wooden", "Axe_Bronze", true },  // armes (Varin Bleuchêne)
				{ "Shield_Wooden", "Crate_Metal", "Anvil", false },        // armures
			};
			for (int k = 0; k < 3; ++k)
			{
				const double a = aMain - 0.07 - 0.048 * k;
				const Vec2 u = Dir(a), p = o + u * 227.0, f = u * -1.0, side{ -u.z, u.x };
				L.stallFronts.push_back(Stall(w, p, f, kGoods[k].cart));
				// Playtest ORA-02 : bannière du service sur mât, du côté libre de l'étal.
				static const char* kGoodsSvc[3] = { "potions", "armes", "armures" };
				ServiceBanner(w, kGoodsSvc[k], p - side * (kGoods[k].cart ? 4.4 : 3.2) + f * 0.3, f);
				Prop(w, kGoods[k].a, p + side * 1.6 + u * 0.3, YawFacing(f), 1.0, 0, 1);
				Prop(w, kGoods[k].b, p - side * (kGoods[k].cart ? 2.8 : 1.5) - u * 0.2, YawFacing(f), 1.0, 0, 2);
				Prop(w, kGoods[k].c2, p + side * 2.4 - u * 0.6, YawFacing(f), 1.0, kSolid, 1, 0.5);
			}
		}
		// Torches du parvis.
		for (int side = -1; side <= 1; side += 2)
		{
			const Vec2 tp = parvis + swSide * (side * 7.0) + swDir * 3.0;
			Prop(w, "Torch_Metal", tp, YawFacing(swDir * -1.0), 1.0, 0, 1, 0.0, 1.4);
			Light(w, c.id + "_parvis_" + std::to_string(side > 0 ? 1 : 0), tp, S.plainY + 1.9, 8.0, 1.6, 1.0, 0.55, 0.18, "torch");
		}

		// --- 3. Chemin du sud-ouest bordé des échoppes des faux devins (8 étals, 2 tentes).
		{
			static const char* kProps[] = { "CandleStick_Triple", "Book_5", "Scroll_1", "Pot_1", "Coin_Pile", "BookStand", "Potion_2", "Chest_Wood" };
			for (int k = 0; k < 8; ++k)
			{
				const double along = 150.0 + 35.0 * k;
				const int side = (k % 2) ? 1 : -1;
				const Vec2 axis = swAt(along);
				const Vec2 f = swSide * static_cast<double>(-side); // comptoir vers le chemin
				const Vec2 p = axis + swSide * (side * 7.5);
				L.stallFronts.push_back(Stall(w, p, f, k % 3 == 2));
				Prop(w, "Table_Large", p + f * 0.2 + swDir * 2.4, YawFacing(f), 0.7, kSolid, 1, 0.8);
				Prop(w, kProps[k], p + f * 0.2 + swDir * 2.4, rng.Range(0.0, 360.0), 1.0, 0, 2, 0.0, 0.57);
				// Playtest ORA-01 : bannière unie sur mât, plantée derrière l'étal (avant : bannière
				// murale à 3,4 m, sans support).
				StandingBanner(w, (k % 2) ? "Banner_Standing_2" : "Banner_Standing_1", p - f * 2.2, f);
				if (k % 2 == 0) Prop(w, "CandleStick_Stand", p + f * 1.2 - swDir * 1.6, 0.0, 1.0, 0, 1);
			}
			for (int k = 0; k < 2; ++k)
			{
				const double along = 168.0 + 140.0 * k;
				const int side = k ? -1 : 1;
				const Vec2 p = swAt(along) + swSide * (side * 9.5);
				const Vec2 door = LongTent(w, p, swSide * static_cast<double>(side), 3.4);
				w.OccupyRect(p, 3.4, 3.6, YawFacing(swSide));
				L.homeDoors.push_back(door);
			}
		}
		// Graphe : chemin du sud-ouest jusqu'à la dernière échoppe.
		{
			std::vector<Vec2> pts;
			for (double a = 0.0; a <= 430.0; a += 9.0) pts.push_back(swAt(a));
			Chain(L, pts, 0);
		}

		// --- Cimetière de Ralilde Sombremorne : hors des tentes, à l'ouest du chemin d'arrivée.
		{
			Vec2 gy = o + Dir(aMain + 0.95) * 398.0;
			for (int attempt = 0; attempt < 40; ++attempt)
			{
				gy = o + Dir(aMain + 0.95 + 0.11 * attempt) * (398.0 + (attempt % 3) * 12.0);
				if (w.InPlayableBounds(gy, 60.0) && !w.IsWater(gy) && !w.IsOccupied(gy, 7.0) && RoadGap(w, gy) > 10.0) break;
			}
			L.hasGraveyard = true;
			L.graveyard = gy;
			w.Occupy(gy, 9.0); // marge : l'océan de tentes est posé après
			for (int k = 0; k < 6; ++k)
			{
				const Vec2 p = gy + Dir(k * kPi / 3.0 + 0.3) * 3.0;
				Prop(w, (k % 2) ? "Pebble_Square_3" : "Rock_Medium_2", p, rng.Range(0.0, 360.0), (k % 2) ? 2.2 : 0.45, 0, 1);
			}
			Prop(w, "CandleStick_Stand", gy, 0.0, 1.0, 0, 1);
		}

		// --- Cinq écuries : enclos aux sorties du camp (routes, chemin du sud-ouest), complétés
		//     dans les plus grands intervalles d'angle.
		{
			std::vector<double> sites;
			for (double a : exits)
			{
				bool dup = false;
				for (double b : sites) dup = dup || std::fabs(std::remainder(a - b, 2.0 * kPi)) < 0.45;
				if (!dup && sites.size() < 5) sites.push_back(a);
			}
			while (sites.size() < 5)
			{
				std::vector<double> sorted = sites;
				std::sort(sorted.begin(), sorted.end(), [](double x, double y) { return std::remainder(x, 2.0 * kPi) < std::remainder(y, 2.0 * kPi); });
				double bestMid = 0.0, bestGap = -1.0;
				for (size_t k = 0; k < sorted.size(); ++k)
				{
					const double a0 = std::remainder(sorted[k], 2.0 * kPi);
					double a1 = k + 1 < sorted.size() ? std::remainder(sorted[k + 1], 2.0 * kPi) : std::remainder(sorted[0], 2.0 * kPi) + 2.0 * kPi;
					if (a1 - a0 > bestGap) { bestGap = a1 - a0; bestMid = 0.5 * (a0 + a1); }
				}
				if (sorted.empty()) bestMid = 0.0;
				sites.push_back(bestMid);
			}
			int made = 0;
			for (double a : sites)
			{
				for (int attempt = 0; attempt < 12; ++attempt)
				{
					const double lat = (attempt % 2 ? -1.0 : 1.0) * (16.0 + 6.0 * (attempt / 2));
					const Vec2 az = Dir(a), ax{ -az.z, az.x };
					const Vec2 fc = o + az * 376.0 + ax * lat;
					const double yaw = YawFacing(az);
					if (!w.InPlayableBounds(fc, 60.0) || RoadGap(w, fc) < 9.0 || w.IsOccupiedRect(fc, 7.5, 5.5, yaw)) continue;
					w.OccupyRect(fc, 7.5, 5.5, yaw);
					const double yawAx = YawAlong(ax), yawAz = YawAlong(az);
					const Vec2 toRoad = ax * (lat > 0 ? -1.0 : 1.0);
					for (double uu = -5.0; uu < 6.0; uu += 2.06)
					{
						Prop(w, "Prop_WoodenFence_Single", fc + ax * uu + az * 4.0, yawAx, 1.0, static_cast<uint8_t>(kSolid | kPiece), 1);
						Prop(w, "Prop_WoodenFence_Single", fc + ax * uu - az * 4.0, yawAx, 1.0, static_cast<uint8_t>(kSolid | kPiece), 1);
					}
					for (double vv = -3.0; vv < 4.0; vv += 2.06)
					{
						if (std::fabs(vv) > 1.2) // entrée côté route
							Prop(w, "Prop_WoodenFence_Single", fc + az * vv + toRoad * 6.0, yawAz, 1.0, static_cast<uint8_t>(kSolid | kPiece), 1);
						Prop(w, "Prop_WoodenFence_Single", fc + az * vv - toRoad * 6.0, yawAz, 1.0, static_cast<uint8_t>(kSolid | kPiece), 1);
					}
					Prop(w, "Barrel_Holder", fc - toRoad * 4.2 + az * 2.2, yawAz, 1.0, kSolid, 1, 0.6);
					Prop(w, "Bucket_Wooden_1", fc - toRoad * 4.2 - az * 1.6, 0.0, 1.0, 0, 2);
					Prop(w, "Bucket_Wooden_1", fc - toRoad * 3.6 - az * 2.4, 70.0, 1.0, 0, 2);
					Prop(w, "Prop_Wagon", fc + az * 8.0, yawAx, 1.0, kSolid, 1, 1.4);
					// Playtest ORA-02 (choix du propriétaire : une bannière par enclos) : à l'entrée,
					// côté route, pictogramme vers la route.
					ServiceBanner(w, "ecurie", fc + toRoad * 7.2 + az * 2.6, toRoad);
					++made;
					break;
				}
			}
			if (made < 5) w.Warn("camp de l'Oracle : " + std::to_string(made) + " ecurie(s) posee(s) sur 5");
		}

		// --- 11. v1.0.141 — Eau (demande du propriétaire du 25/11/2026) : bassins des pèlerins
		//     dans la plaine, hors de l'emprise du camp (roseaux et nénuphars posés par les rives),
		//     abreuvoirs de pierre le long de l'allée entre les anneaux de tentes. Posés avant
		//     l'océan de tentes, qui les contourne.
		int ponds = 0, troughs = 0;
		{
			// Place réservée au veilleur de la grande porte (PNJ posé avec les salles, plus bas).
			w.Occupy(o + FacetN(kMainFacet) * (S.r[kMainFacet] + kLandOut + kStairRun + 5.0) + FacetT(kMainFacet) * 7.0, 3.0);
			for (int k = 0; k < 4; ++k)
			{
				const double R = rng.Range(14.0, 19.0);
				const double water = S.plainY - 0.25;
				bool placed = false;
				for (int attempt = 0; attempt < 10 && !placed; ++attempt)
				{
					const double a = aMain + kPi * 0.25 + k * kPi * 0.5 + (attempt % 2 ? 1.0 : -1.0) * 0.09 * (attempt / 2 + 1) * (attempt > 0);
					const Vec2 cpt = o + Dir(a) * (kPondR + rng.Range(-4.0, 4.0));
					if (!w.InPlayableBounds(cpt, R + 30.0) || RoadGap(w, cpt) < R + 14.0 || w.IsWater(cpt) || w.IsOccupied(cpt, R + 6.0)) continue;
					// Cuvette : fond parabolique sous l'eau, berge raccordée à la plaine sur 8 m.
					const int i0 = std::max(0, w.height.IndexX(cpt.x - R - 10.0)), i1 = std::min(w.height.width - 1, w.height.IndexX(cpt.x + R + 10.0));
					const int j0 = std::max(0, w.height.IndexZ(cpt.z - R - 10.0)), j1 = std::min(w.height.height - 1, w.height.IndexZ(cpt.z + R + 10.0));
					for (int j = j0; j <= j1; ++j)
						for (int i = i0; i <= i1; ++i)
						{
							const double d = std::hypot(w.height.WorldX(i) - cpt.x, w.height.WorldZ(j) - cpt.z);
							double& h = w.height.At(i, j);
							if (d < R) h = water - 1.6 * (1.0 - (d / R) * (d / R)) - 0.3;
							else if (d < R + 8.0) h = Lerp(water + 0.35, h, SmoothStep(R, R + 8.0, d));
						}
					Lake l;
					l.name = c.id + "_bassin_" + std::to_string(k);
					l.center = cpt; l.radiusM = R; l.waterY = water;
					for (int q = 0; q < 20; ++q) // contour CCW (water.bin), bord légèrement irrégulier
					{
						const double aq = q * 2.0 * kPi / 20.0, rr = R * (0.9 + 0.1 * rng.Next());
						l.polygon.push_back(cpt + Dir(aq) * rr);
					}
					w.lakes.push_back(l);
					w.Occupy(cpt, R + 6.0);
					// Abreuvoirs et seaux côté camp, pierres au bord de l'eau.
					const Vec2 in = (o - cpt) * (1.0 / std::max(1e-6, Len(o - cpt))), sd{ -in.z, in.x };
					for (int side = -1; side <= 1; side += 2)
					{
						const Vec2 tp = cpt + in * (R + 3.5) + sd * (side * 4.0);
						Prop(w, "Trough_Stone_1", tp, YawAlong(sd), 1.0, kSolid, 1, 0.9);
						Prop(w, "Bucket_Wooden_1", tp + in * 1.4, rng.Range(0.0, 360.0), 1.0, 0, 2);
						++troughs;
					}
					for (int q = 0; q < 5; ++q)
					{
						const Vec2 rp = cpt + Dir(rng.Range(0.0, 2.0 * kPi)) * (R - 0.5);
						Prop(w, q % 2 ? "Rock_Water_1" : "Rock_Water_2", rp, rng.Range(0.0, 360.0), rng.Range(0.7, 1.1), 0, 1, 0.0, -0.4);
					}
					++ponds;
					placed = true;
				}
			}
			// Abreuvoirs de l'allée (une halte d'eau par traverse, côté gauche).
			for (int k = 0; k < 8; ++k)
			{
				const double a = (k + 0.5) * kPi / 4.0;
				const Vec2 u = Dir(a), sd{ -u.z, u.x };
				const Vec2 tp = o + u * kAlleyR + sd * 7.0 + u * 6.0;
				if (RoadGap(w, tp) < 2.0 || w.IsOccupied(tp, 2.5)) continue;
				Prop(w, "Trough_Stone_1", tp, YawAlong(u), 1.0, kSolid, 1, 0.9);
				Prop(w, "Barrel", tp + sd * 1.8, 0.0, 1.0, kSolid, 1, 0.4);
				Prop(w, "Bucket_Wooden_1", tp - sd * 1.6, rng.Range(0.0, 360.0), 1.0, 0, 2);
				w.Occupy(tp, 3.0);
				++troughs;
			}
			if (ponds < 3) w.Warn("camp de l'Oracle : seulement " + std::to_string(ponds) + " bassin(s)");
		}

		// --- 6 bis. Menhirs bleus (pierres dressées, lueur bleue d'un sur deux).
		//     v1.0.146 (décision du propriétaire du 02/12/2026, BD-T2 p.44 case 1 : au moins neuf
		//     menhirs sur une seule face, près du rocher) : une vingtaine de menhirs GÉANTS de
		//     ≈ 40 m (Oracle_Menhir_Giant_*, billboard : visibles jusqu'à cull_billboard_m),
		//     mêlés à l'océan de tentes (235-405 m du centre). Posés AVANT les tentes, qui les
		//     contournent (w.Occupy), avec leur propre générateur aléatoire. Avant (v1.0.145) :
		//     pierres de 3-5 m à 430-860 m, au-delà de la distance d'affichage depuis le camp.
		{
			Rng mrng(Hash(w.master.seed, HashString(c.id.c_str()), 1146));
			int stones = 0;
			for (int k = 0; k < kMenhirCount; ++k)
			{
				double a = k * 2.0 * kPi / kMenhirCount + mrng.Range(-0.1, 0.1);
				const double a0 = a, r0 = mrng.Range(kMenhirMinR, kMenhirMaxR);
				double r = r0;
				Vec2 p = o + Dir(a) * r;
				// Place libre cherchée en spirale autour du tirage (angle ±, puis distance ±) :
				// services, échoppes, écuries et cimetière occupent déjà une partie de l'anneau.
				for (int attempt = 1; attempt <= 40 && (RoadGap(w, p) < 12.0 || w.IsOccupied(p, 9.0)); ++attempt)
				{
					const int step = (attempt + 1) / 2, sign = (attempt % 2) ? 1 : -1;
					a = a0 + sign * 0.03 * step;
					r = Clamp(r0 + sign * 6.0 * (step / 3), kMenhirMinR, kMenhirMaxR);
					p = o + Dir(a) * r;
				}
				if (RoadGap(w, p) < 12.0 || w.IsOccupied(p, 9.0) || !w.InPlayableBounds(p, 60.0)) continue;
				const double yaw = mrng.Range(0.0, 360.0), sc = mrng.Range(0.95, 1.05);
				Prop(w, (k % 3) ? "Oracle_Menhir_Giant_2" : "Oracle_Menhir_Giant_1", p, yaw, sc, kSolid, 0, 6.0, -0.6);
				w.Occupy(p, 10.0);
				if (k % 2 == 0) BlueLight(w, c.id + "_menhir_" + std::to_string(k), p + Dir(a) * -9.0, w.HeightAt(p) + 18.0, 45.0, 2.2);
				++stones;
			}
			if (stones < 18) w.Warn("camp de l'Oracle : seulement " + std::to_string(stones) + " menhirs");
		}

		// --- 4. L'« océan de tentes » : rangs serrés en deux anneaux (chemin de ronde -> allée,
		//     allée -> avant les menhirs), entrées tournées vers le rocher ; posé après le
		//     cimetière et les écuries (même couronne de rayons), qu'il contourne. Retour propriétaire du
		//     23/11/2026 (« pas assez de tentes autour ») : quinze rangs au lieu de six, tentes de
		//     pèlerins modélisées (Tent_Pilgrim_*, faîtage selon X local, entrée en -X) au lieu
		//     des panneaux de toit ; tentes longues de familles avec leur feu.
		int tents = 0, pennants = 0, fireLights = 0;
		{
			// Playtest ORA-39 (13/12/2026, BD-T3 p.9 cases 3-4 : les pèlerins se lavent à des
			// bacs au lever du jour) : douze abreuvoirs de pierre au bord de l'allée, entre les
			// deux anneaux de tentes, posés avant les tentes (qui les contournent). Positions
			// fixes : aucun tirage aléatoire ajouté.
			for (int k = 0; k < 12; ++k)
			{
				const double a = (k + 0.5) * 2.0 * kPi / 12.0;
				const Vec2 p = o + Dir(a) * (kAlleyR + 4.5);
				if (RoadGap(w, p) < 3.0 || w.IsOccupied(p, 2.5) || !w.InPlayableBounds(p, 20.0)) continue;
				Prop(w, "Trough_Stone_1", p, YawAlong(Dir(a + kPi / 2.0)), 1.0, kSolid, 1, 1.2);
				w.Occupy(p, 2.6);
				const Vec2 q = p + Dir(a) * 2.4; // un seau à côté
				if (!w.IsOccupied(q, 0.4)) { Prop(w, "Bucket_Wooden_1", q, a * 57.29578, 1.0, kSolid, 1, 0.3); w.Occupy(q, 0.4); }
			}

			// Playtest du 20/12/2026 soir (Hubert, au milieu du camp) :
			//  - ORA-52 : « je les désire plus grandes de manière générale » : tentes de pèlerins
			//    ×1,5, pavillons ronds ×1,8 ;
			//  - ORA-50 : pavillons ronds vert uni et bleu uni (Tent_Round_Green_1 / _Blue_1) en
			//    plus du pavillon blanc rayé de rouge ;
			//  - ORA-51 : tentes serrées « pour que les personnages ne puissent pas passer
			//    n'importe où », avec des ruelles étroites (≈ 1,5 m) qui serpentent jusqu'à de
			//    petites places, et des culs-de-sac (validé à 18:57).
			// Tirages propres aux tentes (graine dédiée) : la suite du générateur ne dépend plus
			// du nombre de tentes posées.
			Rng trng(Hash(w.master.seed, HashString(c.id.c_str()), 2012));
			struct TentKind { const char* mesh; double halfX, halfZ, scale; bool round; };
			// Demi-emprises des meshes (X : faîtage, Z : travers ; m, mesurées dans les glTF).
			static const TentKind kPilgrim[5] = {
				{ "Tent_Pilgrim_1", 3.67, 2.06, 1.5, false }, { "Tent_Pilgrim_2", 3.82, 2.13, 1.5, false },
				{ "Tent_Pilgrim_3", 3.37, 1.90, 1.5, false }, { "Tent_Pilgrim_4", 3.67, 2.06, 1.5, false },
				{ "Tent_Pilgrim_5", 3.97, 2.20, 1.43, false } };
			static const TentKind kLong = { "Tent_Pilgrim_Long_1", 4.82, 2.34, 1.5, false };
			static const TentKind kRound[4] = {
				{ "Tent_Striped_1", 3.0, 3.0, 1.8, true }, { "Tent_Round_Green_1", 3.0, 3.0, 1.8, true },
				{ "Tent_Round_Blue_1", 3.0, 3.0, 1.8, true }, { "Tent_Pavilion_1", 3.0, 3.0, 1.8, true } };
			constexpr double kRowDepth = 11.4;   ///< profondeur radiale d'un rang (tente de pèlerin ×1,5)
			constexpr double kTentGap = 0.35;    ///< jour entre deux tentes voisines d'un rang (< 0,6 m : infranchissable)
			constexpr double kLaneClearR = 1.5;  ///< rayon réservé autour de l'axe d'une ruelle (≈ 1,5 m de passage visible)
			constexpr double kPlazaR = 5.5;      ///< rayon d'une petite place

			// 1. Ruelles et petites places, réservées AVANT les tentes (qui les contournent).
			std::vector<Vec2> plazas;
			auto reserve = [&](Vec2 p) { if (w.InPlayableBounds(p, 20.0)) w.Occupy(p, kLaneClearR); };
			auto plaza = [&](Vec2 p) {
				// Sur le tracé d'une ruelle (déjà réservé) : seules les routes l'excluent.
				if (!w.InPlayableBounds(p, 30.0) || RoadGap(w, p) < kPlazaR + 2.0) return;
				w.Occupy(p, kPlazaR);
				plazas.push_back(p);
			};
			// Une ruelle serpente vers l'extérieur de r0 à r1 ; renvoie son tracé (pas de 1 m).
			auto lane = [&](double a0, double r0, double r1, double amp, double wave, double phase) {
				std::vector<Vec2> pts;
				for (double r = r0; r <= r1; r += 1.0)
				{
					const double lateral = amp * std::sin((r - r0) / wave + phase);
					pts.push_back(o + Dir(a0 + lateral / r) * r);
				}
				for (const Vec2& p : pts) reserve(p);
				return pts;
			};
			// Branche latérale (tangentielle) depuis \p from, longueur \p len, sens \p sign.
			auto branch = [&](Vec2 from, double len, double sign, bool endsInPlaza) {
				const Vec2 rel = from - o;
				const double r = std::hypot(rel.x, rel.z);
				const double a = std::atan2(rel.z, rel.x);
				Vec2 last = from;
				for (double s = 1.0; s <= len; s += 1.0)
				{
					const double dr = 3.0 * std::sin(s / 7.0);
					last = o + Dir(a + sign * s / r) * (r + dr);
					reserve(last);
				}
				if (endsInPlaza) plaza(last); // sinon : cul-de-sac
			};
			const int kLanes = 14;
			for (int k = 0; k < kLanes; ++k)
			{
				const double a0 = (k + trng.Range(0.2, 0.8)) * 2.0 * kPi / kLanes;
				// Deux tronçons : chemin de ronde -> allée, puis allée -> bord extérieur.
				const double spans[2][2] = { { kRingR + 4.0, kAlleyR - 3.0 }, { kAlleyR + 3.0, 432.0 } };
				for (const auto& sp : spans)
				{
					const double phase = trng.Range(0.0, 2.0 * kPi);
					const std::vector<Vec2> pts = lane(a0 + trng.Range(-0.05, 0.05), sp[0], sp[1], trng.Range(6.0, 12.0), trng.Range(9.0, 15.0), phase);
					if (pts.size() < 12) continue;
					plaza(pts[pts.size() / 2 + static_cast<size_t>(trng.Below(static_cast<uint32_t>(pts.size() / 4)))]);
					for (int b = 0; b < 2; ++b)
					{
						const size_t at = 5 + static_cast<size_t>(trng.Below(static_cast<uint32_t>(pts.size() - 10)));
						branch(pts[at], trng.Range(14.0, 34.0), b == 0 ? 1.0 : -1.0, trng.Chance(0.45));
					}
				}
			}

			// 2. Rangs de tentes, serrés le long de chaque anneau.
			//    Playtest ORA-56 (21/12/2026, Hubert : « leur disposition est un peu trop en cercle
			//    parfait, il faut la rendre beaucoup moins géométrique ») : les rangs ondulent (même
			//    champ de déformation pour deux rangs voisins, qui restent jointifs), chaque tente
			//    est décalée en avant ou en arrière et tournée de ±15° (une tente de pèlerin sur
			//    quatre en travers), et de petites trouées forment des îlots de tentes.
			//    Playtest ORA-54 (21/12/2026, écarts de 3 à 6 m par endroits) : un emplacement
			//    refusé (ruelle, place, rang voisin) ne laisse plus un trou d'une tente entière ;
			//    on avance d'un mètre et on réessaie, avec une tente de largeur différente.
			const double phaseA = trng.Range(0.0, 2.0 * kPi), phaseB = trng.Range(0.0, 2.0 * kPi);
			auto rowWave = [&](double ang, double r) {
				return 4.0 * std::sin(3.0 * ang + r / 45.0 + phaseA) + 2.5 * std::sin(7.0 * ang - r / 28.0 + phaseB);
			};
			std::vector<double> rows;
			for (double r = kRingR + 9.0; r <= kAlleyR - 8.0; r += kRowDepth) rows.push_back(r);
			for (double r = kAlleyR + 8.0; r <= 430.0; r += kRowDepth) rows.push_back(r);
			int rowIndex = 0;
			for (double row : rows)
			{
				++rowIndex;
				double a = trng.Range(0.0, 2.0 * kPi);
				const double aEnd = a + 2.0 * kPi;
				int slot = 0;
				while (a < aEnd)
				{
					++slot;
					// Trouée d'îlot : un emplacement sur vingt-cinq reste vide (poche fermée par les
					// rangs voisins, pas un passage).
					if (trng.Chance(0.04)) { a += 4.0 / row; continue; }
					// Une tente sur huit est longue (posée en travers), une sur trois des autres
					// est un pavillon rond (blanc rayé, vert, bleu ou blanc pointu).
					const bool isLong = trng.Chance(0.12);
					const bool isRound = !isLong && ((slot * 7 + rowIndex * 3) % 3) == 0;
					const TentKind& kind = isLong ? kLong : (isRound ? kRound[trng.Below(4)] : kPilgrim[trng.Below(5)]);
					const bool across = isLong || (!isRound && trng.Chance(0.25)); // faîtage le long de l'anneau
					// Largeur occupée le long de l'anneau (m) et profondeur radiale.
					const double along = (across ? kind.halfX : kind.halfZ) * kind.scale;
					const double depth = (across ? kind.halfZ : kind.halfX) * kind.scale;
					const double aMid = a + (along + kTentGap * 0.5) / row;
					const double rT = row + rowWave(aMid, row) + trng.Range(-1.2, 1.2);
					const Vec2 t = o + Dir(aMid) * rT;
					const Vec2 radial = Dir(aMid + trng.Range(-0.26, 0.26)); // ±15°
					// X local du mesh le long du faîtage : radial (entrée -X vers le rocher) ou, en
					// travers, le long de l'anneau.
					const Vec2 u = across ? Vec2{ -radial.z, radial.x } : radial;
					const double hx = kind.halfZ * kind.scale, hz = kind.halfX * kind.scale; // hz : le long de u
					// Test d'emprise un peu réduit (grille d'occupation de 1 m) : deux voisines à
					// 0,35 m ne se refusent pas, les ruelles et places restent libres.
					if (!w.InPlayableBounds(t, 40.0) || RoadGap(w, t) < depth + 1.5
						|| w.IsOccupiedRect(t, std::max(1.0, hx - 0.6), std::max(1.0, hz - 0.6), YawFacing(u)))
					{
						a += 1.0 / row; // ORA-54 : on glisse d'un mètre au lieu de sauter la tente
						continue;
					}
					a = aMid + (along + kTentGap * 0.5) / row;
					Prop(w, kind.mesh, t, YawAlong(u), kind.scale * trng.Range(0.97, 1.0), kSolid, 0, std::max(hx, hz) * 0.8);
					w.OccupyRect(t, std::max(1.0, hx - 0.6), std::max(1.0, hz - 0.6), YawFacing(u));
					++tents;
				}
			}

			// 2 bis. Playtest ORA-65 (25/12/2026) : rangs intérieurs, du pied du rocher au chemin de
			//    ronde, qui épousent son contour. Devant chaque escalier, un passage dégagé de 10 m
			//    (22 m devant la grande porte du sud-ouest) mène au chemin de ronde (ORA-40).
			//    Tirages propres (graine dédiée) : le reste du camp ne bouge pas.
			int innerTents = 0;
			{
				Rng irng(Hash(w.master.seed, HashString(c.id.c_str()), 2512));
				for (int k = 0; k < 8; ++k)
				{
					const double foot = S.r[k] + kLandOut + kStairRun, half = k == kMainFacet ? 11.0 : 5.0;
					for (double d = foot; d <= kRingR + 2.0; d += 2.0)
						for (double l = -half; l <= half; l += 2.0)
							w.Occupy(o + FacetN(k) * d + FacetT(k) * l, 1.2);
				}
				for (int row = 0; row < 8; ++row)
				{
					double a = irng.Range(0.0, 2.0 * kPi);
					const double aEnd = a + 2.0 * kPi;
					while (a < aEnd)
					{
						const bool isRound = irng.Chance(0.3);
						const TentKind& kind = isRound ? kRound[irng.Below(4)] : kPilgrim[irng.Below(5)];
						const double hx = kind.halfZ * kind.scale, hz = kind.halfX * kind.scale;
						const double base = BoulderFootR(a) + 4.0 + hz + row * kRowDepth;
						const double aMid = a + (hx + kTentGap * 0.5) / base;
						const double rT = BoulderFootR(aMid) + 4.0 + hz + row * kRowDepth + irng.Range(-0.8, 0.8);
						const Vec2 t = o + Dir(aMid) * rT, u = Dir(aMid + irng.Range(-0.3, 0.3));
						// Le chemin de ronde reste libre (test de route) ; rien au-delà.
						if (rT + hz > kRingR - 3.0 || !w.InPlayableBounds(t, 40.0) || RoadGap(w, t) < hz + 1.0
							|| w.IsOccupiedRect(t, std::max(1.0, hx - 0.6), std::max(1.0, hz - 0.6), YawFacing(u)))
						{
							a += 1.0 / base;
							continue;
						}
						a = aMid + (hx + kTentGap * 0.5) / base;
						// Entrée (-X) vers l'extérieur : on sort de sa tente face au camp.
						Prop(w, kind.mesh, t, YawAlong(u * -1.0), kind.scale * irng.Range(0.97, 1.0), kSolid, 0, std::max(hx, hz) * 0.8);
						w.OccupyRect(t, std::max(1.0, hx - 0.6), std::max(1.0, hz - 0.6), YawFacing(u));
						++tents;
						++innerTents;
					}
				}
			}
			if (innerTents < 150) w.Warn("camp de l'Oracle : seulement " + std::to_string(innerTents) + " tentes au pied du rocher");

			// 3. Vie des petites places : un feu (allumé la nuit), un mât à fanion ou une bannière,
			//    quelques bagages ; les pèlerins y ont leurs points d'attache (homeDoors).
			static const char* kCamp[] = { "Barrel", "Crate_Wooden", "Bag", "Bucket_Wooden_1", "Pot_1", "PackSaddle_1" };
			for (size_t k = 0; k < plazas.size(); ++k)
			{
				const Vec2 p = plazas[k];
				const double a0 = trng.Range(0.0, 2.0 * kPi);
				Prop(w, "Bonfire_Stack_1", p, a0 * 57.29578, 1.0, kSolid, 1, 0.45);
				if (fireLights < 90)
				{
					Light(w, c.id + "_feu_" + std::to_string(fireLights), p, w.HeightAt(p) + 1.1, 14.0, 2.5, 1.0, 0.55, 0.2, "fire");
					w.pointLights.back().autoNight = true; // feux visibles la nuit seulement
					++fireLights;
				}
				const Vec2 mast = p + Dir(a0) * (kPlazaR - 1.2);
				if (k % 2 == 0)
				{
					Prop(w, "Pennant_Pole_1", mast, trng.Range(0.0, 360.0), 1.0, 0, 0);
					++pennants;
				}
				else
					StandingBanner(w, (k % 4 == 1) ? "Banner_Standing_1" : "Banner_Standing_2", mast, p - mast);
				for (int b = 0; b < 2; ++b)
				{
					const Vec2 q = p + Dir(a0 + kPi * (0.6 + 0.5 * b)) * (kPlazaR - 1.4);
					Prop(w, kCamp[trng.Below(6)], q, trng.Range(0.0, 360.0), 1.0, kSolid, 1, 0.45);
				}
				L.homeDoors.push_back(p + Dir(a0 + kPi) * 2.5);
			}
		}

		// --- 6. Plaine de terre craquelée autour du camp (les menhirs : 6 bis, posés avant l'océan
		//     de tentes depuis v1.0.146).
		{
			// v1.0.145 (BD-T2 p.44 case 1, « ce qu'il y a autour ») : plaine de terre craquelée
			// entre le camp et les menhirs (plaques de sol fendu, sans collision).
			for (int k = 0; k < 70; ++k)
			{
				const double a = rng.Range(0.0, 2.0 * kPi), r = rng.Range(440.0, 640.0);
				const Vec2 p = o + Dir(a) * r;
				const double yaw = rng.Range(0.0, 360.0), sc = rng.Range(1.4, 2.6);
				if (RoadGap(w, p) < 4.0 || w.IsOccupied(p, 3.0) || !w.InPlayableBounds(p, 20.0)) continue;
				Prop(w, "Ground_Cracked_1", p, yaw, sc, 0, 1);
			}
		}

		// --- 10. Salle de l'Oracle, couloir de descente, passages conditionnels, PNJ de quête.
		//     v1.0.141 : salles au niveau des portes. v1.0.146 (décisions du 02/12/2026,
		//     BD-T3 p.6-7) : salle de 200 m 12 m sous les portes, couloir de cristal puis grand
		//     escalier depuis la porte SO, bassin central de 100 m ; la salle des Échos devient
		//     une carte instanciée (porte E -> exemplaire du groupe, world/interieurs/).
		{
			const double doorY = S.plainY + kDoorH;         // palier des portes, couloir
			const double floorY = S.plainY + HallFloorH();  // dallage de la salle
			const Vec2 nSO = FacetN(kMainFacet), nE = FacetN(kEchoFacet);
			const Vec2 tSO = FacetT(kMainFacet);
			const double corrEnd = S.r[kMainFacet] + kLandIn - kCorrWall; // haut du couloir (fond)
			// Décor posé à \p yAbove mètres au-dessus du dallage de la salle.
			auto Inner = [&](const char* mesh, Vec2 p, double yaw, double scale, uint8_t flags, double colR, double yAbove) {
				Prop(w, mesh, p, yaw, scale, flags, 0, colR, floorY + yAbove - w.HeightAt(p));
			};

			// Parois : 32 panneaux sculptés (11,25° chacun) et colonnes aux joints ; le panneau
			// face au couloir SO est l'ouverture du grand escalier.
			const int openPanel = static_cast<int>(std::lround(std::atan2(nSO.z, nSO.x) / (2.0 * kPi / kHallPanels) + kHallPanels)) % kHallPanels;
			for (int i = 0; i < kHallPanels; ++i)
			{
				const double a = i * 2.0 * kPi / kHallPanels;
				const Vec2 d = Dir(a);
				if (i != openPanel)
					Inner("Oracle_Hall_Wall", o + d * (kHallWallR + 0.79), YawFacing(d * -1.0), 1.0,
						static_cast<uint8_t>(kSolid | kPiece), 0.0, 0.0);
				const Vec2 dc = Dir(a + kPi / kHallPanels);
				Inner("Oracle_Hall_Column", o + dc * (kHallWallR - 2.2), YawFacing(dc * -1.0), 1.0, kSolid, 1.8, 0.0);
			}
			Inner("Oracle_Vault", o, rng.Range(0.0, 360.0), kHallVaultSc, 0, 0.0, kHallVaultY);

			// Playtest ORA-34 (13/12/2026, demande du propriétaire) : colonnes autour du dais et
			// torches à hauteur d'homme sur les colonnes, anciennes et nouvelles ; la salle est
			// assombrie (ORA-25) et éclairée par ces flammes, allumées jour et nuit (sous la voûte).
			// Tirages aléatoires : aucun (les tirages suivants restent dans le même ordre).
			{
				// Torche murale tournée vers le centre de la salle, posée sur la face d'une colonne.
				// Rayon du fût d'Oracle_Hall_Column entre 1,2 m et 2,7 m de haut (socle carré de 1,8 m
				// jusqu'à 1,2 m, fût rond de 1,30 m évasé à 1,42 m vers le haut).
				constexpr double kColumnShaftR = 1.32;
				auto ColumnTorch = [&](Vec2 colCenter, double colR, const std::string& id) {
					const Vec2 dv = o - colCenter;
					const double dl = Len(dv);
					const Vec2 toCenter = dl > 1e-6 ? dv * (1.0 / dl) : nSO;
					// Playtest 14/12/2026 (« les torches ne sont pas collées aux colonnes ») : \p colR
					// est le rayon du FÛT à hauteur de torche (≈ 1,32 m, pas le socle de 1,8 m) ;
					// la platine du support (z = -0,116 m, ×1,5) vient contre la pierre.
					const Vec2 p = colCenter + toCenter * (colR + 0.116 * 1.5);
					Prop(w, "Wall_Torch_Bracket_1", p, YawFacing(toCenter), 1.5, 0, 0, 0.0, floorY + 1.6 - w.HeightAt(p));
					Light(w, id, p + toCenter * 0.4, floorY + 2.7, 16.0, 2.4, 1.0, 0.58, 0.22, "torch");
				};
				// Colonnes de la paroi : une torche sur deux (16 flammes réparties sur le pourtour).
				for (int i = 0; i < kHallPanels; i += 2)
				{
					const Vec2 dc = Dir((i + 0.5) * 2.0 * kPi / kHallPanels);
					ColumnTorch(o + dc * (kHallWallR - 2.2), kColumnShaftR, c.id + "_torche_paroi_" + std::to_string(i));
				}
				// Couronne de 12 colonnes à 60 m du centre (le dais fait 50 m), décalées de 15° de
				// l'axe du grand escalier : le chemin porte → dais et l'arrivée des téléportations
				// (62 m, sur l'axe) restent dégagés.
				constexpr int kDaisColumns = 12;
				constexpr double kDaisColumnR = 60.0;
				const double axis = std::atan2(nSO.z, nSO.x);
				for (int k = 0; k < kDaisColumns; ++k)
				{
					const double a = axis + (k + 0.5) * 2.0 * kPi / kDaisColumns;
					const Vec2 d = Dir(a);
					const Vec2 cp = o + d * kDaisColumnR;
					Inner("Oracle_Hall_Column", cp, YawFacing(d * -1.0), 1.0, kSolid, 1.8, 0.0);
					ColumnTorch(cp, kColumnShaftR, c.id + "_torche_dais_" + std::to_string(k));
				}
			}

			// Dais (playtest ORA-17, 13/12/2026, BD-T1 p.3 cases 1-2) : 24 secteurs qui couvrent le
			// bassin, dessus à kDaisTopH au-dessus du dallage. Pièces (kPiece) : leur origine est le
			// dessus du dais au centre du disque, posée telle quelle (pas de ré-ancrage au sol) ;
			// collision = boîtes marchables du catalogue (oracle_hall_dais_sector).
			for (int k = 0; k < kDaisSectors; ++k)
				Inner("Oracle_Hall_Dais_Sector", o, 360.0 * k / kDaisSectors, 1.0, static_cast<uint8_t>(kSolid | kPiece),
					0.0, kDaisTopH);
			// Petite fumée du trou (demande du propriétaire : la grande colonne de la BD est l'Oracle
			// qui sort, pas un décor) : elle part du FOND du puits et monte une dizaine de mètres
			// au-dessus du dais (ORA-18 : on ne la voyait pas sortir du trou). Playtest 13/12/2026 :
			// plus de cylindre plein autour du trou, une chute dans le puits est mortelle (demande du
			// propriétaire). L'appel au tirage aléatoire est gardé (ordre des tirages suivants
			// inchangé : tentes, chaînes, cristaux).
			Inner("Oracle_Hole_Smoke", o, rng.Range(0.0, 360.0), 1.0, 0, 0.0, -kWellDepth);
			// Lueur bleutée qui monte du puits, et lumière de la salle réduite (ORA-25 : salle trop
			// claire ; l'éclairage vient désormais surtout des torches des colonnes, ORA-34).
			// Playtest 14/12/2026 (ORA-33, disque du dais encore très clair) : la lueur est
			// descendue DANS le puits (6 m sous le dallage, rayon 26 m) ; elle éclaire les parois
			// et la fumée, plus le disque gravé, qui ne prend que les torches.
			Light(w, c.id + "_oracle", o, floorY - 6.0, 26.0, 1.6, 0.55, 0.75, 1.0);
			for (int k = 0; k < 16; ++k)
			{
				const double a = (k + 0.25) * kPi / 8.0;
				// Chaînes : bout bas 21 m sous l'intrados de la voûte à ce rayon.
				const double r = rng.Range(56.0, 78.0);
				const double vault = kHallVaultY + 23.5 * kHallVaultSc
					* std::sqrt(std::max(0.0, 1.0 - (r / (52.0 * kHallVaultSc)) * (r / (52.0 * kHallVaultSc))));
				Inner("Oracle_Chain_Hanging", o + Dir(a) * r, rng.Range(0.0, 360.0), 1.0, 0, 0.0, vault - 21.0);
				// Amas de cristaux contre les parois (hors de l'axe du grand escalier).
				const Vec2 cp = o + Dir(a + 0.1) * rng.Range(86.0, 89.0);
				if (Dot(Dir(a + 0.1), nSO) < 0.97)
				{
					Inner(k % 2 ? "Oracle_Crystal_Cluster_2" : "Oracle_Crystal_Cluster_1", cp, rng.Range(0.0, 360.0), 1.0, kSolid, kCrystalAutoR, -0.2);
					Light(w, c.id + "_cristal_" + std::to_string(k), cp + (o - cp) * 0.05, floorY + 4.0, 16.0, 1.8, 0.35, 0.6, 1.0);
				}
			}

			// Couloir de cristal (niveau des portes) et grand escalier de descente (T3-P006).
			for (double s = kHallR + 2.0; s < corrEnd - 1.0; s += 6.0)
				for (int side = -1; side <= 1; side += 2)
				{
					const Vec2 cp = o + nSO * s + tSO * (side * (kCorrHalfW - 0.9));
					Prop(w, (static_cast<int>(s) / 6 + side) % 2 ? "Oracle_Crystal_Cluster_1" : "Oracle_Crystal_Cluster_2", cp,
						rng.Range(0.0, 360.0), 0.8, kSolid, 0, kCrystalAutoR, doorY - 0.2 - w.HeightAt(cp));
				}
			for (double s = kHallR + 4.0; s < corrEnd; s += 10.0)
				Light(w, c.id + "_couloir_" + std::to_string(static_cast<int>(s)), o + nSO * s, doorY + 4.0, 12.0, 1.6, 0.4, 0.6, 1.0);
			const double grandYaw = YawFacing(nSO); // l'escalier monte vers le couloir (-Z local)
			for (int i = 0; i < 8; ++i)
			{
				const double s = kHallR - kGrandRun + 1.5 + 3.0 * i;
				for (int col = -3; col <= 3; col += 2)
				{
					const Vec2 p = o + nSO * s + tSO * (col * 1.5);
					const double h = HallFloorH() + kHallDrop * (s - (kHallR - kGrandRun)) / kGrandRun;
					Prop(w, "Stairs_Exterior_Straight", p, grandYaw, 1.5, kStairFlags, 0, 0.0,
						PivotYOffset(w, "Stairs_Exterior_Straight", 0.0, 1.5, S.plainY + h - 0.75 - w.HeightAt(p)));
				}
			}
			// Playtest ORA-61 (25/12/2026, personnage enlisé dans la dune à gauche de l'escalier) : la
			// pente du relief entre le couloir et le dallage débouchait de part et d'autre du haut de
			// l'escalier ; on y glissait sous les marches. Deux joues de pierre sculptée, solides,
			// bordent les 11 derniers mètres et ferment ce creux jusqu'aux parois de la salle.
			for (int side = -1; side <= 1; side += 2)
			{
				constexpr double kCheekSc = 0.6; // 11,3 m de long, 24 m de haut
				const Vec2 wp = o + nSO * (kHallR - 0.5 - 9.4 * kCheekSc) + tSO * (side * (kGrandHalfW + 0.1 + 1.84 * kCheekSc));
				Prop(w, "Oracle_Hall_Wall", wp, YawFacing(tSO * static_cast<double>(-side)), kCheekSc,
					static_cast<uint8_t>(kSolid | kPiece), 0, 0.0, floorY - w.HeightAt(wp));
			}
			// Playtest ORA-63 (25/12/2026, couloir noir à 22 h) : torches murales des deux côtés, comme
			// dans la salle, allumées jour et nuit.
			{
				int t = 0;
				for (double s = kHallR + 5.0; s < corrEnd - 1.0; s += 8.0, ++t)
					for (int side = -1; side <= 1; side += 2)
					{
						const Vec2 in = tSO * static_cast<double>(-side);
						const Vec2 tp = o + nSO * s + tSO * (side * (kCorrHalfW - 0.116 * 1.5));
						Prop(w, "Wall_Torch_Bracket_1", tp, YawFacing(in), 1.5, 0, 0, 0.0, doorY + 1.6 - w.HeightAt(tp));
						Light(w, c.id + "_torche_couloir_" + std::to_string(t) + (side > 0 ? "d" : "g"), tp + in * 0.4,
							doorY + 2.7, 14.0, 2.4, 1.0, 0.58, 0.22, "torch");
					}
			}
			// Haut du couloir. 09/12/2026 : plus de porte intérieure ni de paroi de fond, le
			// couloir rejoint à pied la porte sud-ouest ouverte (voir la boucle des portes).
			const Vec2 inDoor = o + nSO * (corrEnd - 0.8);
			// Parois sculptées des flancs du couloir (06/12/2026) : bords nets et solides, devant le
			// dégagement caché (kNotchClear) ; une seule paroi par flanc, à la longueur du couloir.
			{
				const double corrStart = kHallR - 1.0;
				const double sideSc = std::max(0.6, (corrEnd - corrStart) / 18.8);
				for (int side = -1; side <= 1; side += 2)
				{
					const Vec2 wp = o + nSO * (0.5 * (corrStart + corrEnd)) + tSO * (side * (kCorrHalfW + 1.84 * sideSc));
					Prop(w, "Oracle_Hall_Wall", wp, YawFacing(tSO * static_cast<double>(-side)), sideSc,
						static_cast<uint8_t>(kSolid | kPiece), 0, 0.0, doorY - w.HeightAt(wp));
				}
			}
			Light(w, c.id + "_salle_porte", inDoor - nSO * 4.0, doorY + 6.0, 16.0, 1.8, 0.45, 0.6, 1.0);

			// Ambiance : soleil éteint, lumière froide des cristaux (salle et couloir).
			{
				AmbianceZoneDef z;
				z.id = c.id + "_salle_oracle";
				z.label = "Salle de l'Oracle";
				z.center = o + nSO * 6.0;
				z.radiusM = std::max(kHallR + 2.0, corrEnd - 6.0 + 4.0);
				z.floorY = floorY - kWellDepth - kWellTerrainExtra - 2.0;
				z.topY = floorY + 90.0;
				z.darkness = 0.92; // ORA-25 : salle plus sombre, éclairée par les torches
				w.ambianceZones.push_back(z);
			}
			// Passage conditionnel (shard). Porte E -> exemplaire de la salle des Échos (carte
			// instanciée ; to_* = retour devant la porte). 09/12/2026 : la porte SO n'a plus de
			// passage, elle est ouverte et franchie à pied.
			auto Pass = [&](const std::string& id, const std::string& name, Vec2 from, double fromY, double r, Vec2 to,
					double toY, Vec2 face, std::vector<std::string> quests, uint32_t minGroup, const std::string& denied,
					const std::string& toInstance) {
				PassageDef p;
				p.id = id; p.name = name; p.position = from; p.y = fromY; p.radiusM = r;
				p.destination = to; p.destY = toY + 0.05; p.destYawDeg = YawFacing(face);
				p.requiredQuests = std::move(quests); p.minGroup = minGroup; p.deniedMessage = denied;
				p.toInstance = toInstance;
				w.passages.push_back(std::move(p));
			};
			Pass(c.id + "_porte_e_entree", "Porte de l'est (salle des Echos, exemplaire du groupe)", o + nE * (S.r[kEchoFacet] + kPassInS), doorY, 2.5,
				o + nE * (S.r[kEchoFacet] + kPassOutS), doorY, nE, { "oracle_appel", "oracle_echos" }, 0,
				"La porte de l'est reste close : il faut avoir accepté « L'Épreuve des Échos ».",
				"salle_echos");
			// Vortex de portail de l'entrée du raid (porte E, violet). 09/12/2026 : posé dans le plan
			// de la porte (kDoorVortexS) et non plus sur le déclencheur, 3 m devant.
			Vortex(w, o + nE * (S.r[kEchoFacet] + kDoorVortexS), doorY + 0.2, nE, VortexDef::Kind::Raid, { "oracle_appel", "oracle_echos" });
			// PNJ de quête : veilleur au pied de l'escalier SO, prêtresse sur le dais.
			auto Npc = [&](Vec2 p, Vec2 face, const char* label, const char* role, const char* msg, const char* mesh,
					const char* dialogue, const char* target, double groundOffset) {
				InteractableDef d;
				d.x = p.x; d.z = p.z; d.radius = 2.0; d.npc = true;
				d.groundOffsetM = groundOffset;
				d.label = label; d.role = role; d.message = msg; d.mesh = mesh;
				d.scale = 95.0; d.rotXDeg = -90.0; d.yawDeg = YawFacing(face);
				d.dialogueId = dialogue; d.npcTargetId = target;
				w.interactables.push_back(std::move(d));
				w.Occupy(p, 1.5);
			};
			Npc(o + nSO * (S.r[kMainFacet] + kLandOut + kStairRun + 5.0) + tSO * 7.0, nSO,
				"Veilleur de la grande porte", "Veilleur", "Veilleur : Des milliers attendent l'appel de l'Oracle.",
				"models/characters/humains/Male_Peasant/Male_Peasant.glb", "oracle_veilleur", "npc:oracle_veilleur", 0.0);
			// Playtest ORA-49 (20/12/2026 soir, Hubert : « la prêtresse du dais est bien là mais ne
			// doit pas être sur le dais », « à côté d'une des colonnes ») : au pied de la colonne de
			// la couronne la plus proche de l'axe de la grande porte (60 m du centre, décalée de
			// 15°), côté dais, sur le dallage, tournée vers le puits. Seul PNJ de la salle.
			{
				const double aCol = std::atan2(nSO.z, nSO.x) + 0.5 * 2.0 * kPi / 12.0; // colonne k = 0 (voir ORA-34)
				const Vec2 dCol = Dir(aCol);
				const Vec2 pPriest = o + dCol * (60.0 - 2.6);
				Npc(pPriest, dCol * -1.0, "Prêtresse du dais", "Prêtresse de l'Oracle", "Prêtresse : Tu es entré. Écoute.",
					"models/characters/humains/Female_Peasant/Female_Peasant.glb", "oracle_pretresse", "npc:oracle_pretresse", 0.0);
			}
			// Rocher en cristal bleu au rendu (couche A du splat, client).
			w.crystalLayer = true;
		}

		// --- 12. Champ des épreuves (lot 3 du 08/12/2026) : terrain de quêtes sur la plaine,
		//     au-delà des tentes. Posé en dernier : il prend le premier secteur resté libre.
		BuildOracleTrialGround(w, c, aMain);

		// --- Fin : emprise du camp (créatures écartées, carte), départ éventuel au parvis.
		c.radiusM = kPlainR;
		L.startSpot = parvis + swDir * 4.0;
		L.startYawDeg = YawFacing(swDir * -1.0);
		if (tents < 1200) w.Warn("camp de l'Oracle : seulement " + std::to_string(tents) + " tentes");
		if (pennants < 20) w.Warn("camp de l'Oracle : seulement " + std::to_string(pennants) + " mats a fanion");
		(void)troughs;
	}

	Vec2 OracleHallArrival(Vec2 rockCenter)
	{
		return rockCenter + FacetN(kMainFacet) * kHallArrivalR;
	}

	// La salle des Échos (carte instanciée « interieurs ») est dans OracleEchoHall.cpp.
}
