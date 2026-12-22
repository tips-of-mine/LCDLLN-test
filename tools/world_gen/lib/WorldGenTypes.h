#pragma once

// tools/world_gen — types partagés du générateur de monde « Royaumes ».
//
// Le générateur est un outil OFFLINE déterministe : à partir de la source de
// vérité `game/data/world/<world>/world_master.json` (+ imports explicites du
// contenu existant), il produit toutes les données runtime du monde jouable
// (terrain, eau, décor, bâtiments, PNJ, points de départ, carte).
// Aucune dépendance Vulkan/GLFW (règle d'architecture : pas d'engine_core).
//
// Repère monde GLOBAL : X = est, Z = sud (le nord est en -Z, convention du
// client), Y = altitude (m). L'origine (0,0) est le centre de la cellule de
// l'Oracle `cell_n000_e000` ; 1 case du lore = 1 cellule de 10 km
// (src/shared/world/WorldCells.h).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <zone_builder/JsonDocument.h>

#include "src/shared/world/WorldCells.h"

namespace tools::world_gen
{
	/// Point 2D monde (plan XZ), mètres.
	struct Vec2
	{
		double x = 0.0;
		double z = 0.0;
	};

	inline Vec2 operator+(Vec2 a, Vec2 b) { return { a.x + b.x, a.z + b.z }; }
	inline Vec2 operator-(Vec2 a, Vec2 b) { return { a.x - b.x, a.z - b.z }; }
	inline Vec2 operator*(Vec2 a, double s) { return { a.x * s, a.z * s }; }

	/// Échelle et cadrage du monde (section `scale` du master).
	struct WorldScale
	{
		double cellSizeM = 10000.0;  ///< taille d'une cellule du lore (m) — figée à 10 km
		int    gridCols = 40;        ///< colonnes de grid.rows
		int    westE = -19;          ///< indice E de la colonne la plus à l'ouest
		int    northN = 18;          ///< indice N de la rangée la plus au nord
		double heightScaleM = 1200.0;///< altitude max encodable (r16h normalisé)
		double seaLevelM = 40.0;     ///< niveau de la mer (m)
		int    heightmapRes = 2049;  ///< échantillons par côté d'une cellule (2^k + 1)
	};

	/// Ville / village / camp (section `cities`).
	/// v1.0.140 — VILLE EN GRADINS (relief `acropole` du master, Lhynn) : butte en
	/// terrasses concentriques autour d'un SOMMET (plateforme du palais), décalé du centre
	/// de la ville, et escalier monumental direct du sommet jusqu'à la grand-place.
	/// Profil (distance d au sommet) : plateforme plate de rayon topRadiusM à heightM ;
	/// puis, pour chaque gradin k = 1..terraces, un talus de bankM (pente ≤ 40°, praticable)
	/// et un replat de terraceM, chacun heightM / terraces plus bas ; au-delà du dernier
	/// talus (FootRadiusM), plus rien. L'escalier suit l'axe sommet → centre de la ville
	/// (stairDir), pente 0,6 (marche 0,18 × 0,30 m) depuis le bord de la plateforme jusqu'au
	/// niveau de la grand-place, puis à plat jusqu'à stairBottomM. Revers (côté opposé à la
	/// ville) raidi par backFactor. Copié dans la ville
	/// (CityDef::acropole) et dans son relief (ReliefDef::acropole) au chargement du master.
	struct AcropoleShape
	{
		bool   enabled = false;
		Vec2   summit;               ///< centre de la plateforme du sommet (m, global)
		double heightM = 0.0;        ///< hauteur du sommet au-dessus du plateau de la ville (m)
		double topRadiusM = 0.0;     ///< rayon de la plateforme du sommet (m)
		double terraceM = 0.0;       ///< largeur horizontale d'un replat (m)
		double bankM = 0.0;          ///< largeur horizontale d'un talus (m)
		int    terraces = 0;         ///< nombre de gradins sous le sommet
		Vec2   stairDir{ 1.0, 0.0 }; ///< direction unitaire sommet → centre de la ville
		double stairHalfWidthM = 0.0;///< demi-largeur de la rampe de l'escalier (m)
		double stairBottomM = 0.0;   ///< distance (m) du sommet au pied de l'escalier (bord de la grand-place)
		/// Raideur du revers (côté opposé à la ville : la mer pour Lhynn) : au-delà de la
		/// plateforme, les distances y sont multipliées par backFactor (1 = butte ronde) ; la
		/// butte s'arrête donc plus tôt et ses talus y sont plus raides (falaise, non praticable).
		double backFactor = 1.0;
		/// v1.0.144 (Feyhin Lokcthat, BD-T2 p.7) — rayon de la ville (m, clé `city_radius_m` du
		/// relief, 0 = rayon de son genre) : une ville moyenne perchée couvre toute sa butte.
		double cityRadiusM = 0.0;
		/// v1.0.144 — ville basse au pied du revers (clé `back_town`, défaut false) : rues en
		/// arc et maisons entre le pied de la falaise et l'eau (« beaucoup de maisons en bas »).
		bool backTown = false;
		/// v1.0.144 — escalier de rue (clé `stair_style` = "rue") : volées Stairs_Street_1 de 2,5 m
		/// côte à côte sur la largeur du couloir, au lieu de l'escalier monumental (Lhynn).
		bool streetStairs = false;
		/// Playtest FEY-09 (21/12/2026) — distance (m, depuis le centre de la ville) que les cours
		/// d'eau gardent avec la ville (clé `river_clearance_m`, 0 = rayon de ville + 400 m) : la
		/// ville agrandie tout autour de sa butte garde la boucle de sa rivière au pied.
		double riverClearanceM = 0.0;
		/// Playtest FEY-12 (22/12/2026, dessin en coupe du propriétaire : « tout au même niveau,
		/// pente seulement sur les bords ») — clé `plateau` : la ville entière (rayon de ville + 6 m,
		/// centre plateauCenter = centre de la ville) est un plateau plat heightM au-dessus du
		/// plateau calculé de la ville, bordé d'une pente raide de bankM m qui rejoint le relief
		/// voisin ; ni gradins, ni escalier, ni plateforme réservée. Le sommet (summit, topRadiusM)
		/// ne sert plus qu'à rattacher et placer les monuments (arène, cathédrale), séparés par des
		/// maisons (kPlateau*SideM).
		bool plateau = false;
		Vec2 plateauCenter;
		/// Rayon (m) du plateau d'une ville `plateau` (bord de la pente).
		double PlateauRadiusM() const { return cityRadiusM + 6.0; }
		/// Rayon (m) du pied de la butte (fin du dernier talus) ; plateau : pied de la pente du
		/// bord, mesuré depuis plateauCenter.
		double FootRadiusM() const
		{
			return plateau ? PlateauRadiusM() + bankM : topRadiusM + terraces * bankM + (terraces - 1) * terraceM;
		}
	};

	/// v1.0.143 — VILLE-TOUR (relief `pic` du master, Magistrya, BD-T2 p.19-27) : AIGUILLE
	/// rocheuse au centre d'un lac, couverte de BÂTIMENTS DISTINCTS empilés jusqu'au palais du
	/// sommet, séparés par des CAGES D'ESCALIER praticables (volées en zigzag et paliers) qui
	/// montent du socle au sommet. Silhouette : cône étroit ; l'enveloppe des façades a pour
	/// rayon baseRadiusM au ras du socle et topRadiusM au sommet (linéaire en altitude). Le
	/// rocher reste kTowerRockInsetM en retrait de l'enveloppe (caché par les bâtiments, visible
	/// au fond des cages). Étages : Tiers() niveaux de TierM() m (deux étages de murs), trois
	/// volées par niveau. Cages : shaftsLow régulièrement réparties sous splitM, shaftsHigh
	/// au-dessus (une cage basse sur shaftsLow / shaftsHigh continue jusqu'au sommet, les
	/// autres s'arrêtent sous la coupure) ; la cage 0 regarde entryRad (ponton, portail du
	/// palais). Copié dans la ville (CityDef::tower) et dans son relief au chargement.
	struct TowerShape
	{
		bool   enabled = false;
		Vec2   center;               ///< axe de l'aiguille (m, global) = centre de la ville
		double heightM = 0.0;        ///< altitude du sommet (plateforme du palais) au-dessus du socle (m)
		double topRadiusM = 0.0;     ///< rayon de l'enveloppe des façades au sommet (m)
		double baseRadiusM = 0.0;    ///< rayon de l'enveloppe des façades au ras du socle (m)
		double tierTargetM = 0.0;    ///< hauteur visée d'un niveau de bâtiments (m ; ajustée : Tiers())
		double shaftM = 0.0;         ///< largeur d'une cage d'escalier (m, deux volées côte à côte)
		int    shaftsLow = 0;        ///< nombre de cages sous splitM
		int    shaftsHigh = 0;       ///< nombre de cages au-dessus de splitM (diviseur de shaftsLow)
		double splitM = 0.0;         ///< altitude (au-dessus du socle) du passage shaftsLow → shaftsHigh
		double socleM = 0.0;         ///< largeur du quai du socle au-delà de l'enveloppe basse (m)
		double lakeRadiusM = 0.0;    ///< rayon moyen du lac centré sur l'aiguille (m)
		double entryRad = 0.0;       ///< direction (atan2(z, x), radians) du ponton et de la cage 0
		/// Nombre de niveaux de bâtiments (au moins 1).
		int Tiers() const { return tierTargetM > 0.0 ? std::max(1, static_cast<int>(std::lround(heightM / tierTargetM))) : 1; }
		/// Hauteur exacte d'un niveau (m) : heightM / Tiers().
		double TierM() const { return heightM / Tiers(); }
		/// Premier niveau au-dessus de la coupure des cages (niveaux [0, SplitTier()) : shaftsLow).
		int SplitTier() const { return std::clamp(static_cast<int>(std::ceil(splitM / TierM() - 1e-9)), 1, Tiers()); }
		/// Rayon du bord du socle (quai, au-dessus de l'eau).
		double SocleR() const { return baseRadiusM + socleM; }
		/// Rayon de l'enveloppe des façades à l'altitude \p h (m au-dessus du socle, bornée).
		double EnvelopeR(double h) const
		{
			const double k = heightM > 0.0 ? std::clamp(h / heightM, 0.0, 1.0) : 0.0;
			return baseRadiusM - (baseRadiusM - topRadiusM) * k;
		}
	};

	struct CityDef
	{
		std::string id;
		std::string name;
		std::string cell;        ///< "N003_W009"
		std::string kind;        ///< capitale|grande_ville|ville|forteresse|village|hameau|camp
		std::string race;        ///< humains|elfes|orcs|nains|demons|neutre
		std::string state;       ///< intact|ruine|reconstruction|camp
		std::string faction;
		/// Factions de jeu dont c'est la ville de départ (v1.0.61 : identifiants de
		/// game/data/races/factions.json, ex. "lumiere", "legion" ; avant : races).
		/// Une faction n'a qu'une ville de départ par carte.
		std::vector<std::string> startFor;
		/// Services de la ville (atelier décors, clé `services` du master, recopiée du
		/// lore par tools/lore/sync_services.py) : identifiants du lore (auberge, forgeron,
		/// marche…). Le générateur pose un panneau à pictogramme Sign_Service_<id> devant
		/// le bâtiment de chaque service ; vide = aucun panneau.
		std::vector<std::string> services;
		std::string source;      ///< [BD] … / [INFÉRÉ] …
		std::string description;
		// --- résolu par le générateur ---
		int    n = 0, e = 0;     ///< indices de cellule
		Vec2   center;           ///< centre monde (site choisi dans la cellule)
		double radiusM = 20.0;   ///< rayon urbain (m)
		double plateauY = 50.0;  ///< altitude du plateau aplani (m)
		/// Lieu PROCÉDURAL (enrichissement de cellule) : vide pour une ville du
		/// lore, sinon ferme|bucherons|bandits|ruine|mine|hameau.
		std::string procedural;
		/// Position posée à la main (v1.0.95, clé `position` du master :
		/// `{ "x_m": …, "z_m": … }`, recopiée du lore par tools/lore/sync_positions.py) :
		/// décalage en MÈTRES depuis le CENTRE de la case (X vers l'est, Z vers le sud),
		/// |x|, |z| ≤ 4300 m. true : la ville est posée exactement là (aucune recherche
		/// de site, plateau aplani autour) ; false (clé absente ou null) : site choisi
		/// par le générateur comme avant (centre pour une ville de départ ou ancrée).
		bool   hasPosition = false;
		double positionXM = 0.0;  ///< décalage vers l'est (m), si hasPosition
		double positionZM = 0.0;  ///< décalage vers le sud (m), si hasPosition
		/// Ville SECRÈTE (v1.0.107, clé `secret` du master, défaut false) : absente de la
		/// carte publique (places.json `cities`, carte du continent, rues et bâtiments de
		/// map_features.bin ; v1.0.110 : recopiée dans `secret_places.json`, fichier
		/// réservé au serveur et retiré du paquet client), jamais reliée par les routes (ni réseau
		/// du générateur, ni ancre de case d'une route du lore) et ignorée hors de sa
		/// cellule (peuple des lieux procéduraux voisins). Cimetière et auberge générés
		/// comme ailleurs (respawn_points.txt). Ex. : la ville du Gouffre des Revenus.
		bool   secret = false;
		/// Mise en page dédiée (v1.0.136, clé `layout` du master, défaut vide = agglomération
		/// générique de BuildSettlements) : « oracle » = Camp de l'Oracle bâti selon le plan
		/// (rocher, escaliers, océan de tentes, menhirs ; Oracle.cpp, LORE_BD §16.62) ;
		/// v1.0.143 : « ville_tour » = ville-tour sur une aiguille rocheuse au milieu d'un lac
		/// (Magistrya ; exige un relief `pic` ancré sur la ville, Settlements.cpp, LORE_BD §16.69 ;
		/// v1.0.143 : bâtiments empilés et cages d'escalier, TowerShape).
		std::string layout;
		/// v1.0.140 — ville en gradins (relief `acropole` du master) : vide si la ville n'en
		/// a pas. Le plateau de la ville (plateauY) reste celui de la ville basse ; le sol
		/// d'un point de la ville vaut plateauY + AcropoleOffset(acropole, point).
		AcropoleShape acropole;
		/// v1.0.143 — ville-tour (relief `pic` du master) : vide si la ville n'en a pas. Le
		/// plateau (plateauY) est le SOCLE (quai au ras du lac) ; le sol (rocher) d'un point de
		/// l'aiguille vaut plateauY + TowerOffset(tower, point).
		TowerShape tower;
		/// Apparence propre à la ville (v1.0.142, clé `apparence` du master, objet recopié
		/// du lore par tools/lore/sync_apparence.py ; absente = règles génériques par
		/// type, race et état). Ex. Kendrhir (BD T1) :
		/// `{ "enceinte": "rempart_bois", "donjon": "tour_fleche", "bati": "planches",
		///    "vestiges_siege": true }`.
		struct Appearance
		{
			/// Enceinte : vide = règle générique (rempart / palissade selon le type) ;
			/// « rempart_bois » = rempart de rondins de 20 m, tours, contreforts et portes
			/// de bois ; en état « reconstruction », pans neufs, calcinés et brèches.
			std::string enceinte;
			/// Édifice du point haut : vide = aucun ; « tour_fleche » = donjon à flèche
			/// (flèche en chantier si la ville est en reconstruction).
			std::string donjon;
			/// Bâti : vide = palette générique ; « planches » = maisons de planches
			/// majoritaires (≈ 70 %), ruines de planches en reconstruction.
			std::string bati;
			/// Restes d'un siège passé hors les murs (tour de siège effondrée, mangonneaux
			/// brûlés, mantelets, pieux, échelles), rares et loin des routes.
			bool vestigesSiege = false;
		} apparence;
	};

	/// Point d'intérêt (section `pois`).
	struct PoiDef
	{
		std::string id;
		std::string name;
		std::string cell;
		std::string kind;        ///< monolithe|faille|ruine|portail|foret|etang|champ_bataille|volcan|gouffre|temple|sanctuaire|port|cite|defile|salle ; v1.0.132 : tour|chateau|phare|cascade|pont (forme bâtie, Landmarks.cpp) ; v1.0.140 : palais (sommet d'une acropole) ; v1.0.144 : cathedrale (sommet d'une acropole), arene (arène et ses geôles creusées) ; v1.0.149 (Lune.cpp) : palais_lunaire|terrasse_vers|serre|obelisque|nid_vers|caserne|belvedere
		/// v1.0.132 — état bâti (clé `state` : "" = intact, "ruine") et échelle (clé `scale`, défaut 1,
		/// 0,5 à 2) des formes générées (tour, château, phare, pont).
		std::string state;
		double scale = 1.0;
		std::string description;
		/// Portail (kind "portail") : identifiant du portail APPARIÉ dans l'autre carte
		/// (clé `link`, ex. "enfers:poi_enfers_porte_1"). Vide = portail décoratif.
		std::string link;
		int  n = 0, e = 0;
		Vec2 center;
		/// Altitude du sol au centre (m), relevée sur la heightmap de la cellule
		/// pendant la génération (sortie portals.json). 0 tant que non calculée.
		double y = 0.0;
		/// Décalage (m, repère global : X est, Z sud) du lieu depuis le centre de sa
		/// case (clés `offset_x_m`, `offset_z_m`, v1.0.72), ex. un lieu contre la côte
		/// ouest de la case. 0 = centre de la case (règle historique).
		double offsetX = 0.0, offsetZ = 0.0;
		/// Position posée à la main (v1.0.95, clé `position` : `x_m`, `z_m`, mètres
		/// depuis le centre de la case, X est, Z sud, |x|, |z| ≤ 4300 m). true : le
		/// lieu est posé exactement là — ni écarté de la ville de la case ni des autres
		/// POI — et `offset_x_m` / `offset_z_m` sont ignorés ; false : règle historique.
		bool   hasPosition = false;
		double positionXM = 0.0;  ///< décalage vers l'est (m), si hasPosition
		double positionZM = 0.0;  ///< décalage vers le sud (m), si hasPosition
		/// Lieu SECRET (v1.0.110, clé `secret` du master, défaut false) : grottes des
		/// dragons, entrées ophidiennes cachées, Gouffre des Revenus… Absent de
		/// places.json (carte du jeu, bannières, radar), recopié dans
		/// `secret_places.json` (annuaire des MJ, jamais livré au client). Le lieu reste
		/// généré sur le terrain (aplanissement) : seul son affichage est caché. Interdit
		/// pour un portail relié (`link`) et pour une extrémité de route du lore.
		bool   secret = false;
		/// v1.0.149 (docs/world/PORTAILS.md) — portail relié (`link`) : rayon de déclenchement
		/// (clé `portal_radius_m`, défaut 6 m, borné à 1..12), factions qui passent toujours
		/// (`free_factions`), quêtes exigées des autres (`requires_quests`) et message de refus
		/// (`denied_message`). Recopiés dans portals.json (shard) et sur le vortex (client).
		double portalRadiusM = 6.0;
		std::vector<std::string> freeFactions;
		std::vector<std::string> requiredQuests;
		std::string deniedMessage;
		/// v1.0.149 — point d'arrivée explicite (GLOBAL, m) quand on arrive par ce portail,
		/// posé par le générateur (Tour Carrée : entre l'arche et la porte) ; sinon décalage au sud.
		bool hasArrival = false;
		Vec2 arrival;
	};

	/// Relief local posé à la main (section `reliefs`, v1.0.72), ancré sur le
	/// centre de la case de la ville `city`, où la ville est alors posée (pas de
	/// recherche de site). Ajouté à MacroHeight : fonction pure de la position,
	/// raccord exact entre cellules voisines.
	///  - `colline` : dôme sous une ville perchée — plateau sommital de rayon
	///    `top_radius_m` à `height_m` au-dessus du relief, pente douce jusqu'au pied
	///    (`foot_radius_m`). Les cours d'eau tracés à la main qui partent de la case
	///    naissent au pied (Terrain.cpp, BuildMacroRivers).
	///  - `crevasse` : cul-de-sac — massif de rayon `foot_radius_m` (contour ondulé,
	///    bord extérieur en pente douce) relevé de `height_m`, entaillé d'une fente à
	///    fond plat (demi-largeur `half_width_m`, parois raides de `wall_m`) qui va de
	///    `back_m` derrière la ville jusqu'au-delà du massif, vers la case `open_toward`. Les routes ne franchissent pas les
	///    parois (Roads.cpp) ; `mine` (nom) pose une mine au fond (Places.cpp).
	///  - `massif` (v1.0.77) : relief de crêtes et de pics SANS ville, ancré sur le
	///    centre de la case `cell` décalé de (`offset_x_m`, `offset_z_m`) : dôme de
	///    rayon `foot_radius_m` (contour lobé) haut de `height_m`, découpé par un bruit
	///    en crêtes (crêtes, pics, ravins). Il ne s'applique qu'aux terres déjà
	///    émergées (MacroHeight) : la côte ne bouge pas et le relief monte d'un coup au
	///    rivage (falaises). Le code de la case (forêt…) ne change pas.
	///  - `gouffre` (v1.0.107) : fosse CREUSÉE sous le relief, ancrée sur la ville
	///    `city` posée au fond (position manuelle admise : le gouffre suit la ville) :
	///    fond plat d'altitude ABSOLUE `floorY` (= point le plus bas du pourtour, à
	///    `floor_radius_m` + `wall_m` + 100 m, moins `depth_m`), de rayon
	///    `floor_radius_m` (contour lobé), parois abruptes sur `wall_m` ; galerie de
	///    sortie (`gallery` : points en mètres depuis le centre du gouffre, du fond vers
	///    l'entrée cachée) = fente de `gallery_half_width_m` de demi-largeur, parois de
	///    `gallery_wall_m`, dont le sol reste à `floorY` tant qu'elle traverse le fond
	///    et ses parois, puis monte en pente régulière jusqu'au terrain de l'entrée. Le gouffre ne fait que CREUSER (jamais de relèvement). Les routes
	///    ne le franchissent pas (Roads.cpp), les lieux procéduraux et la faune l'évitent
	///    (Places.cpp, Population.cpp) ; torches posées au fond et le long de la galerie
	///    (Settlements.cpp). Tout reste dans la case de la ville.
	///  - `falaise` (v1.0.120) : côte en falaise de craie (type falaises de Douvres) sur
	///    les cases `cells` : à `beach_m` de la mer, la terre monte d'un coup de `height_m`
	///    sur `wall_m` (paroi presque verticale), puis reste en plateau herbeux ; au pied,
	///    une plage étroite garde l'altitude du rivage. Hors des cases, l'effet s'éteint
	///    sur `fade_m`. La distance à la mer vient d'une grille calculée une fois
	///    (FalaiseCache, à la première demande) sur le relief SANS les falaises : la mer
	///    ne gagne ni ne perd un mètre. Paroi blanche dans le splat (couche « neige »,
	///    seule couche blanche du client) et sur la carte du monde.
	/// v1.0.120 — grille de distance signée à la côte d'une falaise (pas de 24 m, une par falaise).
	struct FalaiseGrid
	{
		double x0 = 0.0, z0 = 0.0;  ///< coin min (m, repère global)
		double step = 24.0;         ///< pas (m)
		int nx = 0, nz = 0;         ///< nombre d'échantillons
		std::vector<float> dist;    ///< distance signée (m) à la côte : > 0 à terre, < 0 en mer
		bool hasOcean = false;      ///< faux : aucune mer dans la grille (grille ignorée)
	};
	/// v1.0.120 — cache paresseux de la grille d'une falaise, construit une
	/// seule fois et de façon sûre entre threads (std::call_once), partagé par les copies
	/// du ReliefDef.
	struct FalaiseCache
	{
		std::once_flag once;
		std::vector<FalaiseGrid> grids;
	};
	struct ReliefDef
	{
		std::string id;
		std::string type;          ///< colline|crevasse|massif|gouffre|falaise|acropole (v1.0.140)|pic (v1.0.143)|neuf_pics (NPK-01)
		std::string cityId;        ///< ville ancrée (posée au centre de sa case) ; vide pour un massif
		std::string cell;          ///< massif : case d'ancrage (identifiant N019_W013)
		double offsetXM = 0.0;     ///< massif : décalage du centre vers l'est (m)
		double offsetZM = 0.0;     ///< massif : décalage du centre vers le sud (m)
		double heightM = 0.0;      ///< hauteur du sommet / des parois au-dessus du relief (m)
		double topRadiusM = 0.0;   ///< colline : rayon du plateau sommital (m)
		double footRadiusM = 0.0;  ///< colline : rayon du pied ; crevasse : rayon du massif (m)
		double halfWidthM = 0.0;   ///< crevasse : demi-largeur du fond de la fente (m)
		double wallM = 0.0;        ///< crevasse : largeur horizontale des parois (m)
		double backM = 0.0;        ///< crevasse : longueur du fond derrière la ville (m)
		std::string openToward;    ///< crevasse : case vers laquelle la fente s'ouvre
		std::string mine;          ///< crevasse : nom de la mine posée au fond (vide = aucune)
		double depthM = 0.0;       ///< gouffre : profondeur du fond sous le point le plus bas du pourtour (m)
		double floorRadiusM = 0.0; ///< gouffre : rayon du fond plat (m, avant lobes)
		double galleryHalfWidthM = 0.0; ///< gouffre : demi-largeur du sol de la galerie (m)
		double galleryWallM = 0.0; ///< gouffre : largeur horizontale des parois de la galerie (m)
		double beachM = 0.0;       ///< falaise : largeur de la plage au pied (m, depuis la mer)
		double fadeM = 0.0;        ///< falaise : extinction hors des cases (m)
		std::vector<std::pair<int, int>> cells; ///< falaise : cases (n, e) du master, puis leurs voisines côtières (',' '_')
		std::shared_ptr<FalaiseCache> falaise;  ///< falaise : grilles de distance à la mer (paresseuses)
		/// Gouffre : tracé de la galerie de sortie, du fond vers l'entrée cachée. Au
		/// chargement : décalages (m, X est / Z sud) depuis le centre du gouffre ; résolu
		/// en positions GLOBALES (le premier point est dans le fond plat).
		std::vector<Vec2> gallery;
		// --- résolu au chargement ---
		int  n = 0, e = 0;         ///< case de la ville (massif : case `cell`)
		Vec2 center;               ///< centre de la case (= centre de la ville ; massif : centre décalé)
		Vec2 dir{ 1.0, 0.0 };      ///< crevasse : direction unitaire de l'ouverture
		uint64_t noiseSeed = 0;    ///< massif : graine du bruit en crêtes (dérivée de l'id)
		double phase = 0.0;        ///< massif : phase des lobes du contour (rad)
		double floorY = 0.0;       ///< gouffre : altitude absolue du fond (m)
		double entranceY = 0.0;    ///< gouffre : altitude du terrain à l'entrée de la galerie (m)
		std::vector<double> galleryAlong; ///< gouffre : abscisse curviligne (m) de chaque point de la galerie
		double galleryExitM = 0.0; ///< gouffre : abscisse (m) où la galerie sort du fond et de ses parois (le sol y quitte floorY)
		AcropoleShape acropole;    ///< acropole (v1.0.140) : forme résolue (sommet, gradins, escalier)
		TowerShape tower;          ///< pic (v1.0.143) : forme résolue (aiguille, cages, socle, lac)
	};

	/// Région nommée (rectangle de cellules, section `regions`).
	/// v1.0.118 — bande de niveaux de référence d'une région pour une faction de jeu
	/// (identifiant de game/data/races/factions.json), recopiée du lore par
	/// tools/lore/sync_levels.py (master : `regions[].levels`).
	struct RegionLevelBand
	{
		std::string faction; ///< faction de jeu (« lumiere », « lune_noire »…)
		int minLevel = 1;    ///< niveau minimal de référence (1..70)
		int maxLevel = 1;    ///< niveau maximal de référence (minLevel..70)
	};

	struct RegionDef
	{
		std::string id;
		std::string name;
		int eMin = 0, eMax = 0, nMin = 0, nMax = 0;
		/// v1.0.118 — niveaux de référence par faction, triés par faction (vide = inconnu) ;
		/// écrits dans places.json pour la couleur du nom de zone côté client.
		std::vector<RegionLevelBand> levels;
	};

	/// PNJ statique interactif importé ou déclaré (donneur de quête, garde…).
	/// Les champs reprennent le schéma `world.interactables.N.*` du client.
	struct InteractableDef
	{
		std::string cityId;      ///< ancrage : position = centre ville + offset (vide = absolu)
		double x = 0.0, z = 0.0; ///< offset (ou absolu si cityId vide)
		double radius = 1.5;
		bool   npc = true;
		std::string label, role, message, mesh;
		double scale = 1.0, rotXDeg = 0.0, yawDeg = 0.0;
		std::string dialogueId, npcTargetId;
		std::vector<std::string> dialogueLines; ///< repli legacy `dialogue.N`
		/// Boîte à outils (07/12/2026) — SIÈGE : le joueur qui interagit s'assoit en (x, z),
		/// tourné vers (seatDirX, seatDirZ) (unitaire), à sa hauteur de sol courante décalée
		/// de seatYOffset mètres. Sans mesh propre (le meuble est un décor de scatter.bin).
		bool   seat = false;
		double seatDirX = 0.0, seatDirZ = 1.0;
		double seatYOffset = 0.0;
		/// Boîte à outils (10/12/2026) — COUCHAGE : la place est un lit ; le joueur s'y allonge
		/// (emote « Lie ») au lieu de s'asseoir. (seatDirX, seatDirZ) va de l'oreiller au pied.
		bool   seatLie = false;
		/// FIX.22 (11/12/2026) — hauteur du dessus de l'assise au-dessus du sol (m). 0 = inconnue :
		/// le client garde alors l'ancien placement (seatYOffset). Sinon il cale le bassin du
		/// personnage sur l'assise, d'après son animation « Sit ». Ignorée pour un lit.
		double seatHeightM = 0.0;
		/// Playtest du 18/12/2026 — PNJ debout sur une plate-forme marchable (dais de l'Oracle) :
		/// hauteur de ses pieds au-dessus du relief (m). 0 = sur le relief (cas général).
		double groundOffsetM = 0.0;
		/// Boîte à outils (07/12/2026) — OBJET À DEUX ÉTATS : identifiant du mécanisme du shard
		/// (world/<w>/mechanisms.json). `mesh` est alors la partie fixe (vide pour une herse) et
		/// `mobileMesh` la partie mobile, que le client affiche fermée ou ouverte.
		std::string mechanism;
		bool   mechanismUsable = false;   ///< le joueur peut l'actionner lui-même
		std::string mobileMesh;           ///< mesh de la partie mobile (chemin relatif au contenu)
		bool   mobileLift = false;        ///< faux : pivot sur la charnière ; vrai : levée verticale
		double hingeX = 0.0, hingeY = 0.0, hingeZ = 0.0; ///< charnière, repère du mesh (m, échelle 1)
		char   hingeAxis = 'x';           ///< axe de la charnière dans le repère du mesh : 'x' ou 'z'
		double travel = 0.0;              ///< course : degrés (pivot) ou mètres à l'échelle 1 (levée)
		bool   baseSolid = true;          ///< la partie fixe bloque le passage
		/// Lot 3 (08/12/2026) — OBJET DE QUÊTE : identifiant de l'objet du shard
		/// (world/<w>/quest_spots.json, nature « object »). Le client envoie « object:<id> » à
		/// la touche d'interaction, puis affiche `message`. Sans état : utilisable par tous.
		std::string questObject;
		double gateHalfWidthM = 0.0;      ///< herse : demi-largeur du mur fermé (m), 0 = aucun mur
		double gateHeightM = 0.0;         ///< herse : hauteur du mur fermé (m)
	};

	/// Lac posé à la main (section `extra_lakes`) : offset depuis le centre de
	/// la ville `city` (ou coordonnées globales absolues si `city` est vide).
	struct ExtraLakeDef
	{
		std::string id;
		std::string cityId;
		double x = 0.0, z = 0.0;
		double radiusM = 20.0;
	};

	/// Cours d'eau tracé à la main (section `river_courses`) : la rivière suit les
	/// centres des cellules listées (8-voisines, à code « rivière » dans la grille ;
	/// la dernière peut être la case d'embouchure, côte ou mer), puis descend vers
	/// la mer. Elle remplace la rivière automatique de la composante de cases
	/// qu'elle traverse. `island_city` : la rivière passe par le centre de cette
	/// ville et se divise en deux bras qui l'entourent (île fluviale, ex. Sysigie).
	struct RiverCourseDef
	{
		std::string id;
		std::string name;                 ///< nom affiché (provisoire « [à nommer] » admis)
		std::vector<std::string> cells;   ///< cases traversées, de la source vers l'aval
		std::vector<std::pair<int, int>> cellNE; ///< (n, e) résolus
		double widthM = 32.0;             ///< largeur à l'embouchure (m), 40 % de moins à la source
		std::string islandCity;           ///< ville entourée par deux bras (vide = aucune)
		/// Lot carte v1.0.129 — `to_sea` (défaut true) : après la dernière case, le cours
		/// descend jusqu'à la mer ; false = il s'arrête dans la dernière case (lac d'arrivée).
		bool toSea = true;
		std::string loreId;               ///< identifiant de la rivière du lore (hydrography.rivers), informatif
		/// v1.0.144 — élargissements locaux du lit (clé `widenings` : `cell`, `x_m`, `z_m`
		/// depuis le centre de la case, `width_m`, `length_m`) : la rivière s'étale sur
		/// length_m autour du point (BD-T2 p.7 : rivière élargie sous le pont de Feyhin).
		/// Plaine basse optionnelle (`valley_m` > 0, `floor_y_m` altitude absolue) : le relief
		/// macro descend vers floor_y_m sur la moitié de length_m autour du point, puis remonte
		/// sur valley_m (la rivière ne coule plus en gorge ; route à niveau, long pont bas).
		/// Playtest FEY-08 (21/12/2026) : `islet` = îlot rocheux posé dans l'élargissement, en aval
		/// du pont (Landmarks.cpp BuildRiverIslets).
		struct Widening { Vec2 center; double widthM = 0.0; double lengthM = 0.0; double valleyM = 0.0; double floorY = 0.0; bool islet = false; };
		std::vector<Widening> widenings;
	};

	/// Route du lore (section `lore_roads`, v1.0.105), recopiée de la collection `routes`
	/// du lore par tools/lore/sync_routes.py. Le générateur (Roads.cpp) la trace en
	/// passant par chaque case de `waypoints` (ville de la case, sinon point praticable
	/// le plus proche du centre) et suit le terrain entre deux cases (A* 250 m).
	struct LoreRoadDef
	{
		std::string id;                    ///< identifiant de la route du lore ("000120")
		std::string type;                  ///< road | imperial_road | path
		std::string fromId;                ///< ville ou POI du master au départ ; vide = jonction / case seule
		std::string toId;                  ///< ville ou POI du master à l'arrivée ; vide = jonction / case seule
		std::vector<std::string> waypoints;///< cases du tracé, extrémités comprises (≥ 2)
		std::vector<std::pair<int, int>> cellNE; ///< (n, e) résolus de chaque case
	};

	/// Escale d'une ligne maritime (v1.0.124) : ville du master et case du ponton.
	struct SeaLineStopDef
	{
		std::string cityId;   ///< ville desservie (identifiant du master)
		std::string cell;     ///< case du ponton ("S005_W004")
		int n = 0, e = 0;     ///< case résolue
	};

	/// Ligne maritime (section `sea_lines`, v1.0.124), recopiée du lore par
	/// tools/lore/sync_sea_lines.py. Le générateur pose un ponton (point de terre au bord
	/// de la mer, au plus près de la ville), son quai et un PNJ capitaine du port à chaque
	/// escale, trace les trajets des bateaux (v1.0.125) et écrit world/<monde>/sea_lines.json
	/// pour le serveur.
	struct SeaLineDef
	{
		std::string id;                    ///< "ligne_maritime_sud"
		std::string name;                  ///< nom affiché
		bool loop = false;                 ///< boucle (sinon aller-retour)
		int priceGoldPerLeg = 10;          ///< or par étape (payé au départ du quai, v1.0.125)
		int boats = 2;                     ///< v1.0.125 — bateaux sur la ligne (1..4)
		int stopSeconds = 30;              ///< v1.0.125 — arrêt à quai (s)
		std::vector<SeaLineStopDef> stops; ///< ≥ 2 escales
	};

	/// Contenu complet du master après chargement + validation.
	/// v1.0.130 — cols des routes du lore à travers les montagnes (Terrain.cpp, MacroHeight) :
	/// grille de 250 m, valeur 0..1 = proximité (≤ 2,5 km) d'un tronçon de route du lore entre
	/// deux cases successives. Calculée une fois, à la première demande (thread-safe).
	struct PassField
	{
		std::once_flag once;
		double originX = 0.0, originZ = 0.0, step = 250.0;
		int width = 0, height = 0;
		std::vector<float> value;
		std::vector<float> anchorDist; ///< v1.0.131 : distance (m, ≤ 6 km) à l'ancre de route la plus proche
	};

	struct WorldMaster
	{
		std::string worldId;
		/// Carte des cellules du monde (WorldCells::CellMap) : dossiers `cell_*` et
		/// zone ids 1 000 000+ pour « royaumes », `enfers_*` et 2 000 000+ pour
		/// « enfers ». Déduite de world_id (identifiant inconnu → Royaumes).
		engine::world::cells::CellMap cellMap = engine::world::cells::CellMap::Royaumes;
		std::string displayName;
		uint64_t    seed = 1;
		WorldScale  scale;
		/// v1.0.130 : cols des routes du lore (partagé entre copies du master ; nul = pas de cols).
		std::shared_ptr<PassField> passes;
		std::vector<std::string> gridRows;      ///< rangées N→S, `gridCols` caractères
		std::vector<std::pair<char, std::string>> legend;
		std::vector<RegionDef> regions;
		std::vector<CityDef> cities;
		std::vector<PoiDef> pois;
		std::vector<InteractableDef> interactables;
		std::vector<ExtraLakeDef> extraLakes;
		std::vector<RiverCourseDef> riverCourses;
		std::vector<ReliefDef> reliefs;         ///< reliefs locaux (v1.0.72)
		/// v1.0.130 — abords calmes des reliefs posés (gouffre, crevasse, colline) : centre et
		/// rayon où le relief garde ses profils historiques. Relevés UNE fois au chargement :
		/// retirer un relief de `reliefs` (monde de référence) ne change pas le terrain alentour.
		struct CalmZone { Vec2 center; double radiusM = 0.0; };
		std::vector<CalmZone> calmZones;
		/// v1.0.130 — disques fermés aux routes autour d'un gouffre (fosse : pied + 125 m ;
		/// entrée cachée de la galerie : 550 m, pour qu'elle reste à l'écart). Relevés au
		/// chargement, comme `calmZones` : le réseau routier ne dépend pas du relief lui-même.
		std::vector<CalmZone> roadBlocks;
		/// Routes du lore (v1.0.105, `lore_roads`). Vide (ex. Enfers) : le générateur
		/// garde son seul réseau calculé (comportement historique).
		std::vector<LoreRoadDef> loreRoads;
		/// Lignes maritimes (v1.0.124, `sea_lines`) : pontons, capitaines du port, bateaux (v1.0.125). Vide = aucune.
		std::vector<SeaLineDef> seaLines;
		/// Réglages fusionnés PAR-DESSUS zone.json (ex. distances de brouillard).
		tools::zone_builder::JsonValue zoneOverrides;
		// Imports du contenu existant (chemins relatifs au content root).
		std::string importZoneConfig;     ///< zone.json dont on recopie les réglages world.*
		std::string importScenery;        ///< scenery.json (world.scenery.N) → scatter
		std::string importBuildings;      ///< buildings.bin (LCBD) recopié tel quel
		std::string importRespawn;        ///< respawn_points.txt recopié (zone id corrigé)
		std::string importSpawners;       ///< spawners.json historique (positions locales)
		std::string importQuestPoi;       ///< POI de quêtes historiques (positions locales)
		std::string importAnchorCity;     ///< ville d'ancrage : tout l'import est translaté sur son centre
		/// Cellules générées par défaut (identifiants du lore « N003_W009 »).
		std::vector<std::string> generatedCells;
		/// Relier les villes de départ : les cellules traversées par les routes qui
		/// les connectent (arbre couvrant de plus courts chemins sur le réseau routier)
		/// sont ajoutées aux cellules générées — on peut aller à pied d'un royaume à
		/// l'autre. Clé `connect_start_cities` (défaut false).
		bool connectStartCities = false;
		/// Marge (m) autour de la chaussée : la cellule voisine est ajoutée quand la
		/// route passe à moins de cette distance de sa frontière. `corridor_margin_m`.
		double corridorMarginM = 300.0;
		/// Cimetières (v1.0.111, section `graveyards` du master ; décision du
		/// propriétaire : toujours exactement 666 dans les Royaumes, exploit du pèlerin).
		///  - `target` : nombre exact attendu pour une génération COMPLÈTE (sans
		///    --cells) ; un autre total fait échouer la génération. 0 = pas de contrôle.
		///  - `fill_empty_cells` : une cellule générée sans cimetière reçoit un cimetière
		///    ISOLÉ (sans ville), au bord d'une route si possible.
		///  - `without_graveyard` : hameaux procéduraux (id) privés de cimetière pour
		///    compenser les cimetières isolés (le total reste `target`).
		///  - `village_only_cells` (v1.0.121, décision du 14/11/2026 « cases sans
		///    cimetière admises ») : cellules ouvertes par les lots de routes où SEULES
		///    les villes et villages du lore ont un cimetière — ni cimetière isolé, ni
		///    cimetière de hameau procédural ; une telle cellule peut n'en avoir aucun.
		///    Paires (nord, est) des identifiants `N013_E017`.
		int graveyardTarget = 0;
		bool graveyardFillEmptyCells = false;
		std::set<std::string> graveyardExcluded;
		std::set<std::pair<int, int>> graveyardVillageOnlyCells;
	};

	/// Bilan d'une génération (journalisé par la CLI, vérifié par les tests).
	struct GenReport
	{
		uint64_t scatterInstances = 0;
		uint64_t scatterMeshes = 0;
		uint64_t buildings = 0;
		uint64_t roads = 0;
		double   roadLengthM = 0.0;
		uint64_t rivers = 0;
		uint64_t lakes = 0;
		uint64_t spawners = 0;
		uint64_t ambientNpcs = 0;
		uint64_t creatures = 0;
		uint64_t respawnPoints = 0;
		uint64_t interactables = 0;
		uint64_t houseTemplates = 0;
		uint64_t cells = 0;
		uint64_t proceduralPlaces = 0;
		uint64_t seaPocketSamples = 0; ///< EAU.5 : échantillons de cuvettes sous la mer comblés
		uint64_t portals = 0;          ///< portails reliés à une autre carte (portals.json)
		uint64_t bridges = 0;          ///< lot carte v1.0.129 : ponts posés (routes × cours d'eau)
		uint64_t landmarks = 0;        ///< lot carte v1.0.132 : lieux bâtis (tours, châteaux, phares, cascades, ponts)
		uint64_t microLandmarks = 0;   ///< v1.0.135 : petits lieux de décor (pierres levées, ruines, camps, champs)
		std::vector<std::string> warnings;
		std::vector<std::string> writtenFiles;
	};
}
