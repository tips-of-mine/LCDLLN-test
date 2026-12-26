#pragma once

// tools/world_gen — contextes de génération.
//
// Deux niveaux (monde découpé en cellules de 10 km, src/shared/world/WorldCells.h) :
//   - GlobalWorld : couche MACRO calculée une fois par exécution sur tout le
//     continent (relief de base, sites des villes, rivières, lacs, routes,
//     points de départ). Tout ce qui traverse une frontière de cellule vit ici,
//     ce qui garantit des cellules voisines raccord au mètre près.
//   - World : contexte d'UNE cellule (heightmap 2049², bâti, décor, PNJ),
//     construit à partir de GlobalWorld puis écrit sur disque.
// Ordre des étapes : RunWorldGen (WorldGen.cpp).

#include "WorldGenTypes.h"
#include "Random.h"

#include <zone_builder/JsonDocument.h>

#include "src/shared/world/WorldCells.h"
#include "src/shared/world/MapFeatures.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace tools::world_gen
{
	/// Grille scalaire régulière couvrant le terrain (échantillons aux NOEUDS :
	/// l'échantillon (i,j) est à (originX + i*step, originZ + j*step)).
	template <typename T>
	struct Grid
	{
		int width = 0;
		int height = 0;
		double originX = 0.0;
		double originZ = 0.0;
		double step = 1.0;
		std::vector<T> data;

		void Init(int w, int h, double ox, double oz, double s, T fill)
		{
			width = w; height = h; originX = ox; originZ = oz; step = s;
			data.assign(static_cast<size_t>(w) * static_cast<size_t>(h), fill);
		}
		T& At(int i, int j) { return data[static_cast<size_t>(j) * width + i]; }
		const T& At(int i, int j) const { return data[static_cast<size_t>(j) * width + i]; }
		bool InBounds(int i, int j) const { return i >= 0 && j >= 0 && i < width && j < height; }
		double WorldX(int i) const { return originX + i * step; }
		double WorldZ(int j) const { return originZ + j * step; }
		/// Indice d'échantillon le plus proche (non borné).
		int IndexX(double x) const { return static_cast<int>(std::lround((x - originX) / step)); }
		int IndexZ(double z) const { return static_cast<int>(std::lround((z - originZ) / step)); }
	};

	/// Couverture végétale EFFECTIVE d'un point : le code du lore, nuancé à
	/// l'échelle du kilomètre — bois et bosquets dans les plaines, clairières et
	/// prairies dans les forêts — pour casser l'uniformité d'une case de 10 km.
	/// Partagé par la végétation et le splat (cohérence sol / arbres).
	inline char EffectiveCover(char code, double x, double z, uint64_t seed)
	{
		if (code == '.' || code == 'r' || code == 'p')
			return Fbm(x, z, 3500.0, 2, seed + 77) > 0.22 ? 't' : code;
		if (code == 'T' || code == 'R' || code == 'L')
			return Fbm(x, z, 2600.0, 2, seed + 78) < -0.45 ? '.' : code; // clairières (FORET.1 : moitié moins)
		return code;
	}

	/// Échantillonnage bilinéaire borné d'une grille de doubles.
	double SampleBilinear(const Grid<double>& g, double x, double z);

	/// Tronçon de route (polyligne monde) entre deux agglomérations.
	struct Road
	{
		std::string fromId, toId;
		std::vector<Vec2> points;     ///< polyligne lissée, pas ~4 m
		std::vector<double> profileY; ///< altitude lissée de la chaussée par point
		double widthM = 5.0;          ///< largeur de chaussée
		bool   major = false;         ///< grande route (entre villes importantes)
		bool   path = false;          ///< chemin local (lieu procédural → réseau) ou sentier du lore
		/// Playtest FEY-16 (23/12/2026) — par point : 1 = la chaussée est portée par un VIADUC
		/// (long pont et ses accès loin au-dessus du sol) : ni remblai ni chaussée au sol, le pont
		/// est bâti par BuildBridges. Vide = aucun. Rempli dans la cellule par ApplyRoads.
		std::vector<uint8_t> viaduct;
		/// Route du lore tracée (v1.0.105) : identifiant de la route du lore (`lore_roads`
		/// du master) dont ce tronçon est issu ; vide = route du générateur ou chemin local.
		/// fromId / toId : ville ou POI du master, vide pour une jonction ou une case seule.
		std::string loreId;
		/// Routes soudées (v1.0.134) : autres routes du lore qui EMPRUNTENT ce tronçon sans
		/// le retracer (corridor commun ou même paire de villes : la chaussée n'existe qu'une
		/// fois). Une route du lore est « présente » sur un tronçon si elle est son loreId ou
		/// figure ici. Vide pour les routes du générateur et les chemins locaux.
		std::vector<std::string> alsoLoreIds;
	};

	/// Rivière (polyligne descendante jusqu'à la mer).
	struct River
	{
		std::string name;
		std::vector<Vec2> points;
		std::vector<double> waterY;   ///< altitude de la surface par point (décroissante)
		std::vector<double> widthM;
		size_t globalStart = 0;       ///< index du 1er point dans la rivière globale (tronçon de cellule)
	};

	/// Lac (disque déformé) à surface plate.
	struct Lake
	{
		std::string name;
		Vec2   center;
		double radiusM = 20.0;
		double waterY = 0.0;
		std::vector<Vec2> polygon;    ///< CCW dans XZ
		/// v1.0.143 — île centrale (rayon, m ; 0 = aucune) : le pic d'une ville-tour. Le lit
		/// n'y est pas creusé (CarveLake) et ce n'est pas de l'eau (World::IsWater).
		double islandRadiusM = 0.0;
		/// Playtest MAG-06 (21/12/2026) — marais : lit peu profond (kTowerMarshDepthM), îlots de
		/// vase à fleur d'eau et roseaux dans l'eau (CarveLake, BuildShoreVegetation).
		bool marsh = false;
		/// Playtest MAG-06 — fosse d'eau profonde du marais (secteur de ±deepHalfRad autour de
		/// deepRad, rayon > île + 8 m) : réception du saut du plongeoir, ni îlot ni roseau.
		double deepRad = 0.0;
		double deepHalfRad = 0.0;
		/// Vrai si (dx, dz), relatif au centre, est dans la fosse profonde d'un marais.
		bool InDeepPool(double dx, double dz) const
		{
			if (!marsh || deepHalfRad <= 0.0) return false;
			if (dx * dx + dz * dz < (islandRadiusM + 8.0) * (islandRadiusM + 8.0)) return false;
			return std::fabs(std::remainder(std::atan2(dz, dx) - deepRad, 6.283185307179586)) < deepHalfRad;
		}
	};

	/// Un bâtiment posé : référence vers un modèle de la bibliothèque.
	struct BuildingPlacementDef
	{
		std::string templateType;     ///< fichier buildings/templates/<type>.json
		std::string variantId;
		std::string displayName;
		Vec2   position;
		double y = 0.0;               ///< offset vertical (0 = posé au sol)
		double yawDeg = 0.0;
		double footprintRadius = 5.0; ///< rayon d'encombrement (occupation)
		/// FIX.12 — emprise rectangulaire (m, repère local du bâtiment) pour la
		/// carte du monde ; 0 = inconnue (la carte dérive alors un carré du rayon).
		double halfW = 0.0;
		double halfD = 0.0;
		std::string cityId;
		Vec2   doorPoint;             ///< point de rue devant la porte (monde)
		bool   isInn = false;
	};

	/// Instance de décor à écrire dans scatter.bin (chemin de mesh en clair ;
	/// la table d'indices est construite à l'écriture, triée).
	struct ScatterDef
	{
		std::string mesh;
		Vec2   position;
		double yOffset = 0.0;
		double yawDeg = 0.0;
		double scale = 1.0;
		double collisionRadius = 0.0;
		double tiltDeg = 0.0;
		uint8_t flags = 0;
		uint8_t cullClass = 0;
	};

	/// Lumière ponctuelle posée par le générateur (v1.0.107 : torches du gouffre).
	/// Écrite dans zone.json (`world.point_lights`) ; lue par le client depuis v1.0.118
	/// (lumières de cellule de DynamicLightSystem, 64 plus proches de la caméra dans
	/// l'UBO) ; le mesh de la torche, lui, est un vrai décor (scatter.bin).
	struct PointLightDef
	{
		std::string id;
		std::string type = "torch";   ///< type DynamicLightType du client (torch)
		Vec2   position;              ///< position GLOBALE (m)
		double y = 0.0;               ///< altitude de la flamme (m)
		double radiusM = 7.0;         ///< portée (m)
		double intensity = 1.6;
		double r = 1.0, g = 0.55, b = 0.18; ///< couleur (flamme orangée)
		/// v1.0.141 — vrai : allumée la nuit seulement (client, `auto_night_light`) ; faux :
		/// jour et nuit (fond du gouffre, salles de l'Oracle, lueurs du rocher).
		bool autoNight = false;
		/// Conditions lunaires (12/12/2026) — phase du cycle des portes (0..7, LunarCalendar.h :
		/// 0 nouvelle lune … 4 pleine lune … 7 dernier croissant) : la lumière ne s'allume que
		/// pendant cette phase (client, `lunar_phase`). -1 = sans condition lunaire.
		int lunarPhase = -1;
	};

	/// Playtest PAN-01 (20/12/2026) — poteau indicateur dont les flèches portent un nom :
	/// position du poteau et, par flèche, la destination (ville ou lieu au bout de la route),
	/// sa direction (vecteur unitaire, repère global) et la distance à vol d'oiseau. Écrit dans
	/// zone.json (`world.signposts`) ; le client affiche les noms près du poteau, et une
	/// lanterne (lumière de cellule) l'éclaire la nuit.
	struct SignpostArrow
	{
		std::string name;     ///< nom affiché (ville ou lieu du master)
		Vec2 dir;             ///< direction de la route vers la destination (unitaire)
		double distanceM = 0.0; ///< distance du poteau à la destination (m, à vol d'oiseau)
	};
	struct SignpostDef
	{
		Vec2 position;        ///< pied du poteau (m, global)
		double y = 0.0;       ///< altitude du pied (m)
		std::vector<SignpostArrow> arrows;
	};

	/// Zone d'ambiance locale (v1.0.107 : « sombre » au fond du gouffre), écrite dans
	/// zone.json (`world.ambiance_zones`) ; lue par le client depuis v1.0.118 (soleil,
	/// ambiant et plafond d'exposition atténués dans le cylindre).
	struct AmbianceZoneDef
	{
		std::string id;               ///< identifiant du relief (gouffre)
		std::string label;            ///< nom du lieu
		Vec2   center;                ///< centre GLOBAL (m)
		double radiusM = 0.0;         ///< rayon horizontal couvert (m)
		double floorY = 0.0;          ///< altitude du fond (m)
		double topY = 0.0;            ///< altitude au-dessus de laquelle la zone cesse (m)
		double darkness = 0.0;        ///< 0 = lumière du jour, 1 = nuit noire
	};

	/// Lore v1.0.141 — passage conditionnel d'une même carte (portes du rocher de
	/// l'Oracle), écrit dans world/<w>/passages.json et lu par le shard seul
	/// (src/shardd/world/DoorPassages.h) : un joueur vivant dans le rayon est replacé au
	/// point d'arrivée si ses quêtes et son groupe remplissent les conditions.
	struct PassageDef
	{
		std::string id;                       ///< identifiant stable
		std::string name;                     ///< nom (journaux du shard)
		Vec2   position;                      ///< centre du déclencheur (GLOBAL, m)
		double y = 0.0;                       ///< altitude du déclencheur (m)
		double radiusM = 2.5;                 ///< rayon de déclenchement (m)
		Vec2   destination;                   ///< point d'arrivée (GLOBAL, m)
		double destY = 0.0;                   ///< altitude d'arrivée (m)
		double destYawDeg = 0.0;              ///< orientation à l'arrivée (informatif)
		std::vector<std::string> requiredQuests; ///< quêtes exigées (acceptée, prête ou terminée)
		uint32_t minGroup = 0;                ///< taille de groupe minimale (0 = aucune)
		std::string deniedMessage;            ///< message système en cas de refus
		/// v1.0.146 : modèle de carte instanciée (world/instances/instance_templates.json) ; non vide =
		/// le joueur rejoint l'exemplaire de son groupe, destination = retour devant la porte.
		std::string toInstance;
		/// v1.0.146 : sortie d'une carte instanciée (carte « interieurs ») : le shard renvoie le
		/// joueur devant la porte par laquelle il est entré (to_* ignoré).
		bool instanceExit = false;
		/// Boîte à outils (07/12/2026) — mécanisme de la même carte (w.mechanisms) qui doit être
		/// ouvert pour passer (herse levée, trappe ouverte) ; vide = aucune condition.
		std::string requiresMechanism;
		/// Conditions lunaires (12/12/2026) — phases du cycle des portes (0..7) pendant
		/// lesquelles le passage s'ouvre (`lunar_phases`) ; vide = à toute phase.
		std::vector<int> lunarPhases;
	};

	/// Boîte à outils (07/12/2026) — OBJET À DEUX ÉTATS (levier, herse, trappe, coffre, zone de
	/// déclenchement), écrit dans world/<w>/mechanisms.json et lu par le shard seul
	/// (src/shardd/world/Mechanisms.h), qui tient son état. Le client l'affiche par un
	/// interactible de même identifiant (InteractableDef::mechanism, zone.json de la cellule).
	struct MechanismGenDef
	{
		std::string id;                    ///< identifiant stable, unique dans le monde
		std::string name;                  ///< nom lisible (journaux du shard)
		std::string kind;                  ///< "lever" | "gate" | "trapdoor" | "chest" | "zone"
		Vec2   position;                   ///< position (GLOBAL, m)
		double y = 0.0;                    ///< altitude (m)
		double radiusM = 2.5;              ///< portée d'interaction, ou rayon de la zone (m)
		std::vector<std::string> opens;    ///< levier : mécanismes ouverts avec lui
		std::vector<std::string> sequence; ///< herse / trappe : leviers exigés dans cet ordre (énigme)
		uint32_t lootSource = 0;           ///< coffre : source dans loot/loot_tables.txt (0 = aucun)
		bool lootRoll = false;             ///< coffre : vrai = gros coffre, butin tiré en groupe ("loot_share": "roll")
		std::string event;                 ///< événement signalé à la carte instanciée à l'ouverture
		uint32_t resetSeconds = 0;         ///< monde persistant : refermé après ce délai (s), 0 = jamais
		std::string notice;                ///< message aux joueurs présents à l'ouverture
	};

	/// Lot 3 (08/12/2026) — POINT ou OBJET DE QUÊTE, écrit dans world/<w>/quest_spots.json et lu
	/// par le shard seul (src/shardd/world/QuestSpots.h). Un point (`spot`) est un disque visé par
	/// les objectifs explorer / survivre / défendre (`spot:<id>`) ; un objet (`object`) est
	/// examiné ou actionné par le joueur (`object:<id>`, objectifs interagir / enquêter / sauver).
	struct QuestSpotGenDef
	{
		std::string id;       ///< identifiant stable, unique dans la carte pour sa nature
		std::string name;     ///< nom lisible (journaux du shard)
		bool   object = false; ///< faux : point ; vrai : objet
		Vec2   position;      ///< position (GLOBAL, m)
		double y = 0.0;       ///< altitude (m)
		double radiusM = 3.0; ///< rayon du disque, ou portée d'interaction (m)
	};

	/// Lot 3 bis (09/12/2026) — point d'un trajet de quête (GLOBAL, m).
	struct QuestRoutePointGen
	{
		Vec2   position;
		double y = 0.0;
	};

	/// Lot 3 bis — embuscade d'une escorte : créatures qui surgissent quand le PNJ escorté
	/// atteint le point \ref atPoint du trajet (≥ 1 : pas au départ).
	struct QuestAmbushGen
	{
		uint32_t atPoint = 1;
		uint32_t archetypeId = 0;
		uint32_t count = 1;
	};

	/// Lot 3 bis — escorte : un PNJ (et, s'il y en a un, son chariot) qui suit un trajet, visée
	/// par l'objectif « escorter » sous `escort:<id>`. Écrit dans world/<monde>/quest_routes.json,
	/// lu par le shard seul (src/shardd/world/QuestRoutes.h).
	struct QuestEscortGenDef
	{
		std::string id;                  ///< identifiant stable, unique dans la carte
		std::string name;                ///< nom affiché dans les messages (« Protégez <nom> »)
		uint32_t archetypeId = 0;        ///< PNJ escorté
		uint32_t wagonArchetypeId = 0;   ///< chariot qui le suit ; 0 = aucun
		double speedMps = 1.8;
		std::vector<QuestRoutePointGen> points;   ///< au moins 2 ; le PNJ apparaît au premier
		std::vector<QuestAmbushGen> ambushes;
	};

	/// Lot 3 bis — garde d'une zone d'infiltration (`zone` = `alertZone` des étapes
	/// « s'infiltrer »). Un point : garde posté, tourné vers yawDeg ; plusieurs : ronde en
	/// aller-retour. Il voit dans un cône de visionDeg degrés, à rangeM mètres (moitié pour un
	/// joueur accroupi). Écrit dans world/<monde>/quest_routes.json.
	struct QuestGuardGenDef
	{
		std::string id;
		std::string zone;
		uint32_t archetypeId = 0;
		double visionDeg = 120.0;
		double rangeM = 14.0;
		double yawDeg = 0.0;             ///< garde posté : regard (0 = +Z, 90 = +X)
		double speedMps = 1.4;
		std::vector<QuestRoutePointGen> points;
	};

	/// 06/12/2026 — vortex de portail (repère visuel d'une entrée de quête ou de raid, et de
	/// la sortie d'une quête non terminée) : écrit dans le zone.json de la cellule
	/// (world.vortices), lu par le client seul (src/client/render/VortexPass.h). Le vortex
	/// tourne devant la porte, sur le déclencheur du passage ; il est vif quand le joueur
	/// remplit les conditions (requiredQuests), terne sinon. Aucune collision.
	struct VortexDef
	{
		/// v1.0.149 : Voyage = arche entre deux cartes (Tour Carrée ↔ Lune), vert des flammes.
		enum class Kind : uint8_t { Quest = 0, Raid = 1, Voyage = 2 };
		Vec2   position;                       ///< centre au sol (GLOBAL, m)
		double groundY = 0.0;                  ///< altitude du sol sous le vortex (m)
		double yawDeg = 0.0;                   ///< orientation : le disque fait face à +Z local tourné de yaw
		double radiusM = 2.5;                  ///< rayon du disque (m)
		Kind   kind = Kind::Quest;             ///< couleur : bleu (quête), violet (raid), vert (voyage)
		std::vector<std::string> requiredQuests; ///< mêmes quêtes que le passage (vide = toujours vif)
		/// v1.0.149 — factions toujours admises (mêmes que le portail : vif pour elles).
		std::vector<std::string> freeFactions;
		/// 09/12/2026 — objet à deux états (mechanisms.json) qui commande le passage : tant qu'il
		/// est fermé, le vortex n'est PAS dessiné (un portail affiché doit être utilisable).
		/// Vide = aucune condition. Même identifiant que PassageDef::requiresMechanism.
		std::string requiresMechanism;
		/// Conditions lunaires (12/12/2026) — mêmes phases (0..7) que le passage qu'il marque
		/// (`lunar_phases`) : hors de ces phases, le vortex est terne. Vide = à toute phase.
		std::vector<int> lunarPhases;
	};

	/// Boîte à outils (06/12/2026) — bloqueur invisible : mur de collision SANS mesh, écrit dans
	/// le zone.json de la cellule (world.blockers) et lu par le client seul (collisionneur de
	/// la cellule, src/client/app/EngineCells.cpp). Boîte orientée : rectangle au sol de
	/// demi-dimensions (halfAlongM, halfThickM) dont l'axe long suit \p along, bornée en
	/// altitude par [baseY, baseY + heightM]. Barrière latérale pure (pas de dessus marchable).
	/// Règle d'usage : double toujours un obstacle visible (docs/world/BOITE_A_OUTILS.md).
	struct BlockerDef
	{
		std::string id;            ///< identifiant stable (journaux, débogage)
		Vec2   center;             ///< centre du rectangle (GLOBAL, m)
		Vec2   along{ 1.0, 0.0 };  ///< axe long, unitaire (x, z)
		double halfAlongM = 1.0;   ///< demi-longueur le long de \p along (m)
		double halfThickM = 0.15;  ///< demi-épaisseur (m)
		double baseY = 0.0;        ///< altitude du bas (m)
		double heightM = 3.0;      ///< hauteur (m) ; ≈ 1,1 m = garde-corps franchissable en sautant
	};

	/// v1.0.146 — arrivée d'un modèle de carte instanciée (écrite dans instance_entries.json,
	/// lue par le shard avec world/instances/instance_templates.json).
	struct InstanceEntryDef
	{
		std::string templateId; ///< modèle (ex. "salle_echos")
		Vec2 position;          ///< arrivée (GLOBAL, m)
		double y = 0.0;         ///< altitude d'arrivée (m)
		double yawDeg = 0.0;    ///< orientation à l'arrivée
	};

	/// Noeud du graphe de rues d'une agglomération (déplacements des PNJ).
	struct StreetNode
	{
		Vec2 p;
		std::vector<int> links;
		/// v1.0.143 — altitude RÉELLE du nœud (m, sol marchable : palier, volée, plateforme),
		/// NaN = sol de la heightmap (cas général). Un graphe 3D (ville-tour) donne une
		/// altitude à chacun de ses nœuds ; les routines qui le parcourent la transmettent au
		/// shard (spawners.json, `routine.realHeight` / `pathY`).
		double y = std::numeric_limits<double>::quiet_NaN();
		bool HasY() const { return !std::isnan(y); }
	};

	/// Résultat de mise en page d'une agglomération.
	struct SettlementLayout
	{
		std::string cityId;
		std::vector<StreetNode> nodes;      ///< graphe de rues (nodes[0] = place)
		std::vector<int> plazaRing;         ///< boucle de ronde autour de la place
		std::vector<Vec2> stallFronts;      ///< emplacements de marchands
		std::vector<Vec2> gatePoints;       ///< portes (sorties de route)
		std::vector<int> buildingIndices;   ///< indices dans World::buildings
		Vec2 innDoor;                       ///< porte de l'auberge (ou place)
		/// TRV-04 (playtest 13/12/2026) — poste de l'aubergiste DANS l'auberge (entre le centre
		/// du bâtiment et la porte : derrière le comptoir) ; valide si hasInnInterior.
		Vec2 innInterior;
		bool hasInnInterior = false;
		Vec2 graveyard;                     ///< cimetière (point de résurrection)
		/// Vrai si un cimetière est réellement bâti pour cette agglomération (villes du
		/// lore et hameaux, sauf `graveyards.without_graveyard` du master, v1.0.111).
		bool hasGraveyard = false;
		/// v1.0.136 — entrées des tentes (Camp de l'Oracle : pas de bâtiment) : domiciles des
		/// villageois en plus des portes des bâtiments de la ville (Population.cpp).
		std::vector<Vec2> homeDoors;
		/// v1.0.143 — altitude réelle de chaque entrée de homeDoors (même taille, ou vide :
		/// sol de la heightmap) : portes des bâtiments de la ville-tour sur les paliers.
		std::vector<double> homeDoorY;
		/// v1.0.143 — nœud du graphe le plus proche de chaque entrée de homeDoors (même
		/// taille, ou vide : recherche en XZ), pour un graphe 3D où plusieurs paliers se
		/// superposent à la même position XZ.
		std::vector<int> homeDoorNode;
		/// v1.0.148 — altitude réelle de chaque entrée de stallFronts (même taille, ou vide :
		/// sol de la heightmap ; NaN pour une entrée au sol) : échoppes des paliers de la
		/// ville-tour (Magistrya : commerces répartis dans les étages).
		std::vector<double> stallFrontY;
		/// v1.0.148 — point regardé par le marchand de chaque entrée de stallFronts (même
		/// taille, ou vide : le centre de la ville) : le palier, pas l'axe de l'aiguille.
		std::vector<Vec2> stallFacePoints;
		/// v1.0.148 — altitude réelle de innDoor (NaN : sol de la heightmap). Auberge de la
		/// ville-tour au milieu de l'aiguille : aubergiste et point de réapparition y sont posés.
		double innDoorY = std::numeric_limits<double>::quiet_NaN();
		Vec2 startSpot;                     ///< point de départ joueur (si ville de départ)
		double startYawDeg = 0.0;
	};

	/// Spawner serveur (format zones/<zone>/spawners.json + extension routine).
	struct SpawnerDef
	{
		std::string id;
		uint32_t archetypeId = 0;
		Vec2   position;
		double y = 0.0;
		uint32_t count = 1;
		uint32_t respawnSec = 60;
		double leashM = 24.0;
		// --- routine (PNJ d'ambiance) ; kind vide = IA de créature historique ---
		std::string routineKind;            ///< tour|patrol|post|wander
		std::vector<Vec2> path;
		/// v1.0.143 — altitude réelle de chaque point de \p path (même taille) quand
		/// \p realHeight : le shard suit cette altitude (paliers et volées de la ville-tour)
		/// et le client pose le PNJ sur la surface marchable sous elle (pas sur la heightmap).
		std::vector<double> pathY;
		bool realHeight = false;
		double wanderRadiusM = 0.0;
		double pauseMinSec = 0.0, pauseMaxSec = 0.0;
		std::string schedule;               ///< always|day|night
		double pauseChance = 0.35;          ///< probabilité de pause à chaque point
		bool pingPong = false;
		bool hasFacePoint = false;          ///< poste : point regardé à l'arrêt
		Vec2 facePoint;
		// --- ETAPE4.4 : agenda de métier (prioritaire sur la routine côté shard) ---
		std::string agendaProfession;       ///< fermier|artisan|marchand|aubergiste|pretre|flaneur ; vide = pas d'agenda
		std::map<std::string, std::vector<Vec2>> agendaPlaces; ///< home|work|tavern|market|square|temple → points
	};

	/// Point de respawn (cimetière / auberge).
	struct RespawnDef
	{
		std::string type;                   ///< graveyard|inn
		Vec2 position;
		double y = 0.0;
		std::string faction;                ///< "-" = neutre
		/// v1.0.114 — identifiant STABLE d'un cimetière (vide pour une auberge), écrit en
		/// jeton final `gy=<id>` de respawn_points.txt : id de la ville ou du hameau
		/// (`CityDef::id`), `isole_<cellule>` pour un cimetière isolé. Le shard s'en sert
		/// pour l'exploit des 666 cimetières (visites mémorisées par personnage).
		std::string graveyardId;
	};

	/// Point de départ d'une faction de jeu (consommé par le master à la création,
	/// v1.0.61) ; la race est celle de la ville (repli par race de start_locations.json).
	struct StartLocationDef
	{
		std::string faction;   ///< faction de jeu (entrée de CityDef::startFor)
		std::string race;      ///< race de la ville de départ (CityDef::race)
		std::string cityId;
		Vec2 position;
		double y = 0.0;
		double yawDeg = 0.0;
	};

	/// Occupation fine (1 m) CREUSE : seules les tuiles de 64 m touchées sont
	/// allouées (une cellule de 10 km pleine pèserait 100 Mo).
	class SparseOccupancy
	{
	public:
		static constexpr int kTile = 64;
		void Set(int x, int z);
		bool Get(int x, int z) const;
		void Clear() { m_tiles.clear(); }
	private:
		static int64_t Key(int tx, int tz) { return (static_cast<int64_t>(tz) << 32) ^ static_cast<uint32_t>(tx); }
		std::unordered_map<int64_t, std::vector<uint8_t>> m_tiles;
	};

	// =========================================================================
	// Couche MACRO (tout le continent)
	// =========================================================================

	/// Relief de base (avant villes, eau et routes) : fonction PURE du master et
	/// de la position globale. Comprend les reliefs locaux du master (ReliefOffset :
	/// colline, crevasse v1.0.72, massif v1.0.77) et, appliqués en dernier, les
	/// gouffres (v1.0.107, jamais de relèvement). Aux Enfers, la palette (v1.0.83)
	/// ne change pas l'altitude. \return altitude (m) en (x, z) globaux. Terrain.cpp
	double MacroHeight(const WorldMaster& m, double x, double z);
	/// Code de biome du lore sous (x, z), bords bruités. Terrain.cpp
	/// = MacroBiomeFromWarp(MacroBiomeWarp(x, z)).
	char MacroBiome(const WorldMaster& m, double x, double z);
	/// Position DÉFORMÉE (\p bx, \p bz, m) dont MacroBiome lit la case du lore : (x, z)
	/// plus trois bruits (longueurs d'onde 13,3 km, 3,5 km, 300 m). Fonction pure.
	/// Terrain.cpp
	void MacroBiomeWarp(const WorldMaster& m, double x, double z, double& bx, double& bz);
	/// Code du lore de la case qui contient la position déformée (\p bx, \p bz).
	/// Terrain.cpp
	char MacroBiomeFromWarp(const WorldMaster& m, double bx, double bz);
	/// Majorant RIGOUREUX de la pente de la déformation de MacroBiomeWarp (m de
	/// déplacement de bx ou bz par m parcouru, en norme euclidienne) : la pente du bruit
	/// de gradient (GradNoise2) est au plus 12,57 par unité de treillis (quintique :
	/// 6,285 par axe, ×√2, ×1,41421356), d'où, pour les trois Fbm pondérés,
	/// 12,57 × (1,3/1,33 × 3/1,75 + 0,3/0,35 × 2/1,5 + 380/300 × 3/1,75) ≈ 62,8 ;
	/// arrondi à 64. Sert à SplatBiomeGrid (Output.cpp) pour réutiliser une valeur
	/// voisine sans changer le résultat.
	inline constexpr double kMacroBiomeWarpLipschitz = 64.0;
	/// Majorant rigoureux de la pente des bruits de EffectiveCover (Fbm 2 octaves de
	/// longueur d'onde 3500 m et 2600 m) : 12,57 × 2/1,5 / 2600 ≈ 0,00645 par m ;
	/// arrondi à 0,0066.
	inline constexpr double kEffectiveCoverNoiseLipschitz = 0.0066;
	/// Code du lore de la case (n, e) (' ' = mer hors grille). Terrain.cpp
	char LoreCode(const WorldMaster& m, int n, int e);
	/// v1.0.83 : la carte du master est-elle les Enfers ? Le générateur y applique
	/// la palette infernale (splat sans herbe ni neige, pas de broussailles ni de
	/// conifères, carte du monde en roche rouge, basalte, cendre et lave) ; les
	/// Royaumes gardent la palette historique, octet pour octet.
	inline bool IsInfernalMap(const WorldMaster& m) { return m.cellMap == engine::world::cells::CellMap::Enfers; }
	/// Carte des Intérieurs (v1.0.146) : salles d'instance seules — ni lieux procéduraux,
	/// ni végétation, ni micro-repères, ni faune (la roche hors des salles est inaccessible).
	inline bool IsInteriorMap(const WorldMaster& m) { return m.cellMap == engine::world::cells::CellMap::Interieurs; }
	/// Carte de la Lune (v1.0.149, docs/world/PORTAILS.md) : base de la Lune Noire — relief de
	/// cratères (LunarCraterOffset), sol de régolithe (splat lunaire), ni végétation vivante, ni
	/// eau, ni champs ; rochers, petits lieux lunaires et faune de vers (Lune.cpp).
	inline bool IsLunarMap(const WorldMaster& m) { return m.cellMap == engine::world::cells::CellMap::Lune; }
	/// v1.0.149 — relief des cratères de la Lune (m, à ajouter à MacroHeight) : cuvettes à
	/// rebord sur trois échelles (≈ 250-550 m, 60-160 m, 12-40 m de rayon), effacées près des
	/// villes et des lieux ; grande cuvette de la cité (rebord à ≈ 800 m) autour d'une capitale.
	/// 0 hors de la Lune. Fonction PURE du master et de la position.
	double LunarCraterOffset(const WorldMaster& m, double x, double z);
	/// v1.0.83 : présence de lave en (x, z), dans [0, 1] (0 hors des Enfers) :
	/// mers de lave autour des lieux `volcan` (≈ 1,7 km de rayon, bord bruité) et
	/// fleuves de lave sinueux (≈ 80-120 m de large) dans le biome volcanique `V`,
	/// écartés des villes et des lieux (≈ 0,9 km). Fonction PURE du master et de la
	/// position (raccord exact entre cellules). Pas de matériau émissif côté client :
	/// la lave n'est qu'une couleur (carte du monde) et un sol de terre (splat). Terrain.cpp
	double InfernalLavaAt(const WorldMaster& m, double x, double z);
	/// Élévation (m) apportée en (x, z) par UN relief local (`reliefs` du master,
	/// v1.0.72) : dôme d'une colline, massif entaillé d'une crevasse ; massif de
	/// crêtes sans ville (v1.0.77), avant le masque des terres émergées. Terrain.cpp
	double ReliefContribution(const ReliefDef& r, double x, double z);
	/// Crevasse : largeur (m) de la pente douce extérieure du massif, de part et
	/// d'autre de `foot_radius_m` (au moins `wall_m`, 40 % du rayon). Terrain.cpp
	double CrevasseOuterSlopeM(const ReliefDef& r);
	/// v1.0.120 — écart d'altitude (m) d'une falaise `r` en (x, z), × poids des cases :
	/// côté mer (côte nette tirée d'un masque lissé), les îlots du marais côtier sont noyés
	/// à 1,5 m sous la mer ; côté terre, plage et mares sont comblées au niveau du rivage,
	/// puis la paroi monte de height_m (± 15 %) sur wall_m après beach_m. \param baseH
	/// altitude sans les reliefs locaux (m). Construit au besoin les grilles de distance
	/// signée à la côte (thread-safe). Fonction pure. Terrain.cpp
	double FalaiseOffset(const WorldMaster& m, const ReliefDef& r, double x, double z, double baseH);
	/// v1.0.120 — part de paroi de falaise en (x, z), dans [0, 1] (max des falaises du
	/// master) : 1 sur la bande de la paroi (de beach_m à beach_m + wall_m de la mer)
	/// des cases de falaise, 0 ailleurs ; sert au splat (craie blanche) et à la carte.
	/// \param extraM élargit la bande vers l'intérieur des terres (m) : la carte du monde,
	///        dont un pixel fait plus que la paroi, la dessine ainsi en liseré blanc. Terrain.cpp
	double FalaiseWallAt(const WorldMaster& m, double x, double z, double extraM = 0.0);
	/// Playtest FAL-02 (20/12/2026 soir) — poids [0, 1] du PIED des falaises de craie en (x, z) :
	/// éboulis au bas de la paroi et haut de la plage (où le générateur pose des rochers). Terrain.cpp
	double FalaiseFootAt(const WorldMaster& m, double x, double z);
	/// Somme des reliefs locaux du master en (x, z) ; incluse dans MacroHeight.
	/// \param baseH altitude (m) du relief sans les reliefs locaux : les massifs
	///        (v1.0.77) ne s'appliquent que là où elle dépasse la mer (côte inchangée). Terrain.cpp
	double ReliefOffset(const WorldMaster& m, double x, double z, double baseH);
	/// Gouffre (v1.0.107) : altitude (m) en (x, z) une fois la fosse et sa galerie
	/// creusées dans le relief \p h (fond plat à r.floorY, sol de la galerie en pente
	/// régulière de r.floorY, à sa sortie du fond, jusqu'à r.entranceY). Ne relève jamais : rend au plus \p h ;
	/// hors de la boîte du gouffre, rend \p h exactement. Fonction pure. Terrain.cpp
	double GouffreHeight(const ReliefDef& r, double x, double z, double h);
	/// Gouffre : rayon (m) du fond plat dans la direction \p angleRad (atan2(dz, dx)),
	/// contour lobé de ± 13 % autour de floor_radius_m. Terrain.cpp
	double GouffreFloorRadiusAt(const ReliefDef& r, double angleRad);
	/// Gouffre : distance (m) de \p p à l'axe de la galerie ; \p outAlong reçoit
	/// l'abscisse curviligne (m, depuis le fond) du point le plus proche. Terrain.cpp
	double GouffreGalleryDistance(const ReliefDef& r, Vec2 p, double* outAlong);
	/// Vrai si \p p est dans le gouffre \p r (fond et parois) ou dans sa galerie
	/// (sol et parois), élargis de \p marginM. Faux pour un autre type de relief. Terrain.cpp
	bool InGouffre(const ReliefDef& r, Vec2 p, double marginM);
	/// InGouffre pour tous les gouffres du master. Terrain.cpp
	bool InAnyGouffre(const WorldMaster& m, Vec2 p, double marginM);
	/// Relief local ancré sur la ville \p cityId (nullptr si aucun). Terrain.cpp
	const ReliefDef* ReliefOfCity(const WorldMaster& m, const std::string& cityId);
	/// v1.0.140 — acropole : altitude (m, au-dessus du plateau de la ville) des gradins à la
	/// distance \p d (m) du sommet, SANS l'escalier : heightM sur la plateforme, puis un palier
	/// plus bas par gradin (talus linéaires de bankM, replats de terraceM), 0 au-delà du pied.
	/// Fonction pure. Terrain.cpp
	double AcropoleTerrace(const AcropoleShape& a, double d);
	/// v1.0.140 — acropole : altitude (m, au-dessus du plateau de la ville) en \p p (global) :
	/// gradins (AcropoleTerrace) et, dans l'axe sommet → ville, rampe de l'escalier monumental
	/// (pente 0,6 depuis le bord de la plateforme jusqu'au niveau de la grand-place, raccord de
	/// 4 m sur les côtés). 0 si la forme est désactivée. Fonction pure. Terrain.cpp
	double AcropoleOffset(const AcropoleShape& a, Vec2 p);
	/// Playtest FEY-01 (14/12/2026) — arrivée des téléportations vers une ville en gradins
	/// (tp_x, tp_z de places.json) : dans l'axe sommet → ville, au milieu du premier replat
	/// entier au-delà du pied de l'escalier (ou sur la plaine, au-delà du pied de la butte) ;
	/// jamais dans un talus. Fonction pure. Terrain.cpp
	Vec2 AcropoleArrival(const AcropoleShape& a);
	/// v1.0.140 — vrai si \p p est sur la plateforme du sommet d'une acropole du master
	/// (rayon topRadiusM + \p marginM). Terrain.cpp
	bool OnAcropoleSummit(const WorldMaster& m, Vec2 p, double marginM);
	/// Playtest FEY-09 (21/12/2026, décision du propriétaire) — sommet d'une acropole qui porte
	/// à la fois une arène et une cathédrale (Feyhin Lokcthat : « le colisée au sommet, la
	/// cathédrale à côté ») : arène décalée de kAcropoleArenaSideM d'un côté de l'axe de
	/// l'escalier, cathédrale de kAcropoleCathedralSideM de l'autre (m, perpendiculaire à stairDir).
	inline constexpr double kAcropoleArenaSideM = 28.0;
	inline constexpr double kAcropoleCathedralSideM = 44.0;
	inline Vec2 AcropoleSide(const AcropoleShape& a) { return Vec2{ -a.stairDir.z, a.stairDir.x }; }
	/// Playtest FEY-12 (22/12/2026, dessin du propriétaire : « maison, colisée, maison, cathédrale,
	/// maison ») — ville en plateau : arène et cathédrale écartées du sommet, des rues de maisons
	/// passent entre elles.
	inline constexpr double kPlateauArenaSideM = 70.0;
	inline constexpr double kPlateauCathedralSideM = 70.0;
	/// FEY-12 — niveau du sol (m) de la ville où arrivent ses routes : le plateau surélevé d'une ville
	/// en plateau, sinon son plateau calculé (ville basse d'une acropole à gradins).
	inline double CityGroundY(const CityDef& c) { return c.acropole.enabled && c.acropole.plateau ? c.plateauY + c.acropole.heightM : c.plateauY; }
	inline double AcropoleArenaSideM(const AcropoleShape& a) { return a.plateau ? kPlateauArenaSideM : kAcropoleArenaSideM; }
	inline double AcropoleCathedralSideM(const AcropoleShape& a) { return a.plateau ? kPlateauCathedralSideM : kAcropoleCathedralSideM; }
	/// Centres de l'arène et de la cathédrale posées au sommet d'une acropole (Landmarks.cpp ;
	/// emprises réservées par Settlements.cpp pour une ville en plateau).
	inline Vec2 AcropoleArenaCenter(const AcropoleShape& a) { return a.summit - AcropoleSide(a) * AcropoleArenaSideM(a); }
	inline Vec2 AcropoleCathedralCenter(const AcropoleShape& a) { return a.summit + AcropoleSide(a) * AcropoleCathedralSideM(a); }
	/// Demi-emprise (m) réservée autour de la cathédrale d'une ville en plateau (nef, clocher, parvis).
	inline constexpr double kPlateauCathedralReserveM = 30.0;
	/// Rayon extérieur (m, échelle 1) des gradins d'une arène (mur à arcades, Landmarks.cpp).
	inline constexpr double kArenaStandsROuterM = 37.5;
	/// v1.0.143 — ville-tour : hauteur (m) du socle au-dessus de la surface du lac (le
	/// tablier du ponton y est posé : les pieux du Boardwalk_Deck_1, 1,6 m, touchent l'eau).
	inline constexpr double kTowerSocleAboveWaterM = 1.6;
	/// v1.0.143 — ville-tour : distance (m) entre la rive du lac et l'ancre des routes (au-delà
	/// de la zone interdite aux routes autour d'un lac sur la grille de 250 m, rayon + 60 m) ;
	/// un chemin pavé relie l'ancre à la tête du ponton.
	inline constexpr double kTowerRoadReachM = 260.0;
	/// Playtest MAG-06 (21/12/2026) — ville-tour « dans le marais » : débarcadère de bois devant
	/// la cage 0, au bout du ponton (profondeur radiale depuis le pied de l'aiguille et
	/// demi-largeur, m) ; la place (arrivée des téléportations, nœud 0 du graphe) est en son milieu.
	inline constexpr double kTowerLandingDeckM = 14.0;
	inline constexpr double kTowerLandingHalfM = 8.0;
	/// Playtest MAG-06 — salle des geôles sur son soubassement de pierre (profondeur radiale et
	/// largeur de la salle, largeur du passage devant sa façade, m).
	inline constexpr double kTowerPrisonDepthM = 12.0;
	inline constexpr double kTowerPrisonWidthM = 24.0;
	inline constexpr double kTowerPrisonWalkM = 5.5;
	/// Playtest MAG-06 — profondeur (m) du marais sous la surface (lit du lac d'une ville-tour).
	inline constexpr double kTowerMarshDepthM = 1.2;
	/// Playtest MAG-06 — profondeur (m) de la fosse du marais sous le plongeoir (on y nage).
	inline constexpr double kTowerPoolDepthM = 4.0;
	/// Playtest MAG-06 — place de la ville-tour : milieu du débarcadère, dans l'axe d'entrée.
	/// Même point pour la place (Settlements.cpp) et l'arrivée des téléportations (Output.cpp).
	inline Vec2 TowerPlazaPoint(const TowerShape& t)
	{
		return t.center + Vec2{ std::cos(t.entryRad), std::sin(t.entryRad) } * (t.baseRadiusM + 1.0 + kTowerLandingDeckM * 0.55);
	}
	/// Playtest NPK-03 (22/12/2026, « des escaliers pour aller sur l'autel qui est tout en haut ») —
	/// pic central du Mont des Neuf Pics : butte dont le sommet plat (rayon kNeufPicsTopRadiusM)
	/// porte l'autel, kNeufPicsAltarRiseM au-dessus de la clairière, pied à kNeufPicsFootRadiusM ;
	/// escalier taillé (pente 0,6 ≈ 31°, celle des escaliers de rue) vers le pont.
	inline constexpr double kNeufPicsAltarRiseM = 42.0;
	inline constexpr double kNeufPicsTopRadiusM = 10.0;
	inline constexpr double kNeufPicsFootRadiusM = 34.0;
	inline constexpr double kNeufPicsStairSlope = 0.6;
	/// Longueur (m) de chaque rampe du pont (NPK-04, 25/12/2026 : franchissable à pied).
	inline constexpr double kNeufPicsBridgeRampM = 28.0;
	inline constexpr double kNeufPicsStairHalfWidthM = 4.5;
	/// Distance (m) du centre au pied de l'escalier, dans l'axe du pont : la rampe descend aussi
	/// les ~4 m du dôme de l'île entre le centre et ce pied (le générateur la prolonge jusqu'au sol).
	inline constexpr double kNeufPicsStairFootM = kNeufPicsTopRadiusM + (kNeufPicsAltarRiseM + 4.0) / kNeufPicsStairSlope;
	/// Arrivée des téléportations au Mont des Neuf Pics : au pied de l'escalier, 10 m plus loin
	/// vers le pont. Même point pour le générateur (Output.cpp) et son test.
	inline Vec2 NeufPicsArrival(Vec2 center, Vec2 bridgeDir) { return center + bridgeDir * (kNeufPicsStairFootM + 10.0); }
	/// v1.0.143 — ville-tour : retrait horizontal (m) du rocher sous l'enveloppe des façades.
	/// Assez grand pour que le rocher reste SOUS chaque palier de cage (contrôlé par le test).
	inline constexpr double kTowerRockInsetM = 18.0;
	/// v1.0.143 — ville-tour : profondeur (m, radiale) d'un palier de cage d'escalier.
	inline constexpr double kTowerLandingM = 1.8;
	/// v1.0.143 — ville-tour : volée d'escalier Stair_Interior_Rails (échelle 1 : montée 3,95 m,
	/// marches de -0,24 à +4,32 m le long de -Z local, largeur 1,72 m) ; mise à l'échelle pour
	/// monter exactement un tiers de niveau.
	inline constexpr double kTowerStairRiseM = 3.95;
	inline constexpr double kTowerStairFrontM = 0.24;
	inline constexpr double kTowerStairBackM = 4.32;
	inline constexpr double kTowerStairHalfWidthM = 0.86;
	/// v1.0.148 — plongeoir du sommet de la ville-tour (décision du propriétaire du
	/// 06/12/2026) : planche de bois en saillie hors du parapet du palais, à l'opposé du
	/// portail (derrière le laboratoire, côté lac). Longueur (m) au-delà du parapet, largeur
	/// (m) et ouverture du parapet (m, de part et d'autre de l'axe).
	inline constexpr double kTowerBoardLengthM = 8.0;
	inline constexpr double kTowerBoardWidthM = 2.0;
	inline constexpr double kTowerBoardGapHalfM = 1.6;
	/// v1.0.148 — exploit secret du plongeoir (catalogue `exploits`, migration 0122 ; nom choisi
	/// par le propriétaire le 06/12/2026) : sauter du plongeoir et finir dans l'eau du lac.
	inline constexpr const char* kTowerJumpExploitCode = "exploit_six_cents_metres_de_foi";
	inline constexpr const char* kTowerJumpExploitTitle = "Quatre Cents Mètres de Foi"; // MAG-06 (21/12/2026) : tour de 400 m
	/// v1.0.148 — direction (radians, atan2(z, x)) du plongeoir : à l'opposé de l'entrée.
	inline double TowerBoardRad(double entryRad) { return entryRad + 3.14159265358979323846; }

	/// v1.0.143 — une volée d'une cage d'escalier de la ville-tour (repère de la cage : rayon
	/// depuis l'axe de l'aiguille, décalage tangentiel \p lane).
	struct TowerFlight
	{
		int    level = 0;            ///< niveau de palier du bas (0 = socle) ; trois par niveau de bâtiments
		int    tier = 0;             ///< niveau de bâtiments
		bool   inward = true;        ///< monte vers l'aiguille (sinon vers le lac)
		double lane = 0.0;           ///< décalage tangentiel de l'axe de la volée (m)
		double rBottom = 0.0;        ///< rayon du bord de la première marche (m)
		double rTop = 0.0;           ///< rayon du bord de la dernière marche (m)
		double yBottom = 0.0;        ///< altitude du pied (m au-dessus du socle)
		double rise = 0.0;           ///< montée (m)
	};
	/// v1.0.143 — un palier d'une cage d'escalier (bande radiale [rIn, rOut], toute la largeur).
	struct TowerLanding
	{
		int    level = 0;
		double y = 0.0;              ///< altitude du dessus (m au-dessus du socle)
		double rIn = 0.0, rOut = 0.0;
		bool   outer = true;         ///< palier côté lac (sinon côté aiguille)
	};
	/// v1.0.143 — ville-tour : direction (radians) de la cage \p j ∈ [0, shaftsLow).
	double TowerShaftAngle(const TowerShape& t, int j);
	/// v1.0.143 — ville-tour : nombre de niveaux de bâtiments que la cage \p j gravit. Les
	/// cages continues (j multiple de shaftsLow / shaftsHigh) vont jusqu'au sommet, sauf celle
	/// qui fait face au laboratoire du palais (à l'opposé de entryRad), qui s'arrête un niveau
	/// sous le sommet ; les autres s'arrêtent un niveau sous la coupure (SplitTier()).
	int TowerShaftTiers(const TowerShape& t, int j);
	/// v1.0.143 — ville-tour : vrai si la cage \p j existe au niveau \p tier (le vide de la cage
	/// monte jusqu'au plafond du dernier niveau gravi).
	bool TowerShaftOpenAt(const TowerShape& t, int j, int tier);
	/// v1.0.143 — ville-tour : rayon du bord extérieur d'une cage au niveau \p tier : en retrait
	/// de toutes les façades voisines (un bâtiment couvre au plus trois niveaux).
	double TowerShaftOuterR(const TowerShape& t, int tier);
	/// v1.0.143 — ville-tour : échelle des volées (montée d'un tiers de niveau).
	double TowerStairScale(const TowerShape& t);
	/// v1.0.143 — ville-tour : volées de la cage \p j, du socle à son dernier palier (zigzag :
	/// volée paire vers l'aiguille sur la voie gauche, impaire vers le lac sur la voie droite).
	/// Fonction pure. Terrain.cpp
	std::vector<TowerFlight> TowerShaftFlights(const TowerShape& t, int j);
	/// v1.0.143 — ville-tour : paliers de la cage \p j (un par niveau de palier, du socle au
	/// dernier) ; chacun couvre l'arrivée de la volée du dessous et le départ de celle du
	/// dessus, plus kTowerLandingM. Fonction pure. Terrain.cpp
	std::vector<TowerLanding> TowerShaftLandings(const TowerShape& t, int j);
	/// v1.0.143 — ville-tour : altitude du ROCHER (m, au-dessus du socle) en \p p (global) :
	/// cône kTowerRockInsetM en retrait de l'enveloppe, sommet un demi-mètre sous la
	/// plateforme du palais, socle (0) jusqu'à SocleR(), puis -1e9 au-delà (le lac).
	/// Fonction pure. Terrain.cpp
	double TowerOffset(const TowerShape& t, Vec2 p);
	/// v1.0.143 — vrai si \p p est sur la plateforme du sommet d'un pic du master (rayon
	/// topRadiusM + \p marginM). Terrain.cpp
	bool OnTowerSummit(const WorldMaster& m, Vec2 p, double marginM);
	/// v1.0.143 — point où les routes du monde aboutissent pour la ville \p c : son centre,
	/// sauf pour une ville-tour (au milieu d'un lac) : sur la rive, dans la direction du
	/// ponton, kTowerRoadReachM au-delà du rayon du lac. Fonction pure. Terrain.cpp
	Vec2 CityRoadAnchor(const CityDef& c);
	/// v1.0.144 — plaines basses des élargissements de rivière (clés `valley_m`, `floor_y_m`) :
	/// altitude \p h (m) en (x, z) abaissée vers floor_y_m autour de l'élargissement (moitié de
	/// length_m), raccord sur valley_m ; inchangée ailleurs. Appliquée au terrain de la cellule
	/// et au profil des routes, PAS au relief macro (le tracé des rivières n'en dépend pas).
	double ValleyLowered(const WorldMaster& m, double x, double z, double h);
	/// v1.0.144 — rayon d'emprise (m) d'une arène (POI de genre `arene`, Landmarks.cpp) :
	/// gradins, rampe des geôles et dégagement compris, à l'échelle du POI. Sert à la
	/// réservation de l'emprise dans la ville (Settlements.cpp) et au plateau (Terrain.cpp).
	double ArenaFootprintM(const PoiDef& p);

	struct GlobalWorld
	{
		WorldMaster master;
		std::string contentRoot;
		std::string outputRoot;
		/// PORTAL.1 — dossier de l'affiche du portail web (option --portal-out) ;
		/// vide = pas d'affiche. Hors de game/data : jamais livrée au client.
		std::string portalOutDir;

		/// Emprise de la grille du lore (m, repère global).
		double minX = 0.0, minZ = 0.0, maxX = 0.0, maxZ = 0.0;
		/// Grille grossière (250 m) du relief de base sur tout le continent.
		Grid<double> coarse;

		std::vector<CityDef> cities;    ///< villes du lore, sites résolus
		std::vector<PoiDef> pois;       ///< lieux remarquables, centres résolus
		std::vector<River> rivers;      ///< polylignes globales (pas 6 m)
		std::vector<Lake> lakes;        ///< lacs du lore + lacs manuels
		/// Réseau routier final (profil en long global) : routes du lore tracées
		/// (v1.0.105, Road::loreId non vide) + routes du générateur gardées pour relier
		/// les villes de départ ; sans `lore_roads` au master, le seul réseau du générateur.
		std::vector<Road> roads;
		/// Réseau calculé par le générateur seul (Kruskal + voisines, comportement
		/// historique), avant le tri v1.0.105. Sert aux corridors des villes de départ
		/// (AddStartCorridors) : les cellules jouables ne dépendent pas des routes du lore.
		/// v1.0.134 : aussi rempli sans `lore_roads` (g.roads en est alors la version soudée :
		/// un corridor commun n'y est tracé qu'une fois).
		std::vector<Road> generatorRoads;
		std::vector<Vec2> startCenters; ///< centres des villes de départ

		/// v1.0.125 — trajet d'un bateau pour une étape (escale from → to) d'une ligne
		/// maritime : polyligne monde (m). Les étapes d'un aller-retour ne sont stockées
		/// que dans le sens aller.
		struct SeaRoute
		{
			std::string lineId;
			size_t from = 0, to = 0;
			std::vector<Vec2> points;
		};
		/// v1.0.125 — quai d'une escale : 30 m au large du ponton, cap du bateau à quai.
		struct SeaDock
		{
			std::string lineId;
			size_t stop = 0;
			Vec2 position;
			double yawDeg = 0.0; ///< cap (0 = +Z, sens horaire vu de dessus comme le regard du ponton)
		};
		/// v1.0.125 — pleine mer sur la grille grossière (1 par nœud de `coarse`) : nœuds sous
		/// la mer de 3 m au moins, dans une composante connexe de 500 nœuds au moins (les
		/// cuvettes du relief sous le niveau de la mer n'en sont pas). BuildMacroSeaRoutes.
		std::vector<uint8_t> openSea;
		/// Trajets grossiers (macro, avant les cellules) : servent à ajouter les cellules de mer.
		std::vector<SeaRoute> seaRoutes;
		/// Trajets définitifs de quai à quai (après les cellules) et quais : sea_lines.json.
		std::vector<SeaRoute> seaLegs;
		std::vector<SeaDock> seaDocks;

		GenReport report;

		const CityDef* FindCity(const std::string& id) const;
		void Warn(const std::string& msg) { report.warnings.push_back(msg); }
	};

	// =========================================================================
	// Contexte d'UNE cellule
	// =========================================================================

	/// TRV-03 (playtest 13/12/2026) — devant d'un bâtiment de service (enseigne posée par
	/// PlaceServiceSigns) : Population y poste le PNJ du service.
	struct ServiceFront
	{
		std::string service;  ///< jeton du lore (forgeron, armures, armes, potions, temple…)
		Vec2 position;        ///< sur la rue, devant la porte, à côté de l'enseigne
		Vec2 facePoint;       ///< point regardé à l'arrêt (la rue, les clients)
	};

	struct World
	{
		const GlobalWorld* g = nullptr;
		WorldMaster master;        ///< copie du master (seed, échelle, imports)
		std::string contentRoot;   ///< lecture (master, imports, existence des meshes)
		std::string outputRoot;    ///< écriture des sorties (= contentRoot en usage normal)

		engine::world::cells::CellCoord cell;
		std::string cellName;      ///< "cell_n003_w009"
		uint32_t zoneId = 0;       ///< identifiant numérique serveur de la cellule

		// Cadrage du terrain (coin min de la cellule, côté 10 km).
		double terrainOriginX = 0.0;
		double terrainOriginZ = 0.0;
		double terrainSizeM = 10000.0;

		// Champs à la résolution de la heightmap (≈ 4,9 m pour 2049²).
		Grid<double> height;        ///< altitude finale (m)
		Grid<char>   biome;         ///< code de cellule du lore (bords bruités)
		Grid<float>  roadDist;      ///< distance à la chaussée la plus proche (m)
		Grid<float>  riverDist;     ///< distance au lit de rivière le plus proche (m)
		Grid<uint8_t> urban;        ///< 1 = emprise urbaine, 2 = place/rue
		/// v1.0.136 — peinture du splat (vide sauf besoin) : 1 = roche de l'Oracle (roche +
		/// neige pâle ; cristal bleu au rendu depuis v1.0.141), 2 = pierre blanche (escaliers,
		/// paliers), 3 = dallage des salles intérieures (v1.0.141) ; prioritaire sur le reste
		/// du splat (Output.cpp, ComputeSplat). Grille vide = aucune peinture.
		Grid<uint8_t> paint;
		/// FORET.1 — densité forestière (0..255) de la cellule, kForestMaskResolution²
		/// texels sur terrainSizeM (BuildForestMask) ; écrite dans terrain_forest.frms.
		std::vector<uint8_t> forestMask;
		int forestMaskRes = 0;
		SparseOccupancy occupied;   ///< occupation fine (1 m) pour bâtiments/props

		std::vector<CityDef> cities;  ///< agglomérations DE la cellule (lore + procédurales)
		std::vector<PoiDef> pois;     ///< lieux remarquables de la cellule
		std::vector<Road> roads;      ///< tronçons globaux découpés + chemins locaux
		std::vector<River> rivers;    ///< tronçons de rivières traversant la cellule
		std::vector<Lake> lakes;      ///< lacs recoupant la cellule
		std::vector<BuildingPlacementDef> buildings;
		/// TRV-03 — devants des bâtiments de service, par identifiant de ville (Settlements → Population).
		std::map<std::string, std::vector<ServiceFront>> serviceFronts;
		/// Playtest LHY-02 (19/12/2026) — point d'arrivée des téléportations (`tp_x`, `tp_z` de
		/// places.json) déplacé sur un sol libre, par identifiant de ville. Calculé par
		/// ComputeFreeArrivals tant que la grille d'occupation et le relief existent (ils sont
		/// libérés avant les sorties globales, qui ne voyaient donc plus les maisons).
		std::map<std::string, Vec2> freeArrivals;
		/// Playtest MAG-13 / FEY-20 (25/12/2026) — arrivée des téléportations vers un LIEU bâti
		/// (palais au sommet de Magistrya, arène et cathédrale de Feyhin), posée par son
		/// constructeur (Landmarks.cpp) ; \c y : altitude du centre du joueur (m), NaN = au sol.
		struct PoiArrival { Vec2 pos; double y = std::numeric_limits<double>::quiet_NaN(); };
		std::map<std::string, PoiArrival> poiArrivals;
		std::vector<ScatterDef> scatter;
		std::vector<SettlementLayout> layouts;
		std::vector<SpawnerDef> spawners;
		std::vector<RespawnDef> respawns;
		/// v1.0.124 — pontons des lignes maritimes posés dans CETTE cellule (BuildSeaPontons).
		struct SeaPonton
		{
			std::string lineId;   ///< ligne maritime
			size_t stopIndex = 0; ///< escale dans la ligne
			Vec2 position;        ///< point d'arrivée (terre, au bord de l'eau), m
			double y = 0.0;       ///< altitude du sol au point d'arrivée, m
			double yawDeg = 0.0;  ///< regard vers la mer
			/// v1.0.125 — quai (bateau à l'arrêt, 30 m au large dans le regard du ponton) et
			/// point de pleine mer (nœud de g.openSea) relié au quai par une ligne droite en eau.
			Vec2 dock;
			Vec2 openSea;
		};
		std::vector<SeaPonton> seaPontons;
		/// v1.0.148 — défi de saut d'une ville-tour posé dans CETTE cellule (plongeoir du
		/// sommet → lac), écrit dans world/<monde>/jump_challenges.json (shard seulement) :
		/// exploit débloqué par un saut du plongeoir terminé dans l'eau du lac.
		struct JumpChallenge
		{
			std::string id;          ///< identifiant stable (saut_<ville>)
			std::string cityId;      ///< ville-tour
			std::string exploitCode; ///< code de l'exploit (catalogue `exploits`)
			std::string exploitTitle;///< titre affiché au déblocage
			Vec2 center;             ///< axe de l'aiguille (m, global)
			double summitY = 0.0;    ///< altitude du dallage du sommet (m)
			double waterY = 0.0;     ///< surface du lac (m)
			double socleRadiusM = 0.0; ///< bord du socle (m) : en deçà, ce n'est pas le lac
			double lakeRadiusM = 0.0;  ///< rayon moyen du lac (m)
			Vec2 boardTip;           ///< bout du plongeoir (m, global)
			double startRadiusM = 0.0; ///< rayon de départ admis autour du bout du plongeoir (m)
		};
		std::vector<JumpChallenge> jumpChallenges;
		std::vector<StartLocationDef> starts;
		std::vector<InteractableDef> interactables; ///< résolus (positions absolues)
		std::vector<PointLightDef> pointLights;     ///< lumières ponctuelles (v1.0.107, données)
		std::vector<SignpostDef> signposts;         ///< PAN-01 (20/12/2026) : flèches nommées des poteaux
		std::vector<AmbianceZoneDef> ambianceZones; ///< zones d'ambiance locales (v1.0.107, données)
		std::vector<PassageDef> passages;           ///< passages conditionnels (v1.0.141, shard)
		std::vector<VortexDef> vortices;            ///< vortex de portail (06/12/2026, client)
		std::vector<BlockerDef> blockers;           ///< bloqueurs invisibles (boîte à outils, client)
		std::vector<InstanceEntryDef> instanceEntries; ///< arrivées des cartes instanciées (v1.0.146, shard)
		std::vector<MechanismGenDef> mechanisms;    ///< objets à deux états (07/12/2026, shard)
		std::vector<QuestSpotGenDef> questSpots;    ///< points et objets de quête (lot 3, shard)
		std::vector<QuestEscortGenDef> questEscorts; ///< escortes (lot 3 bis, shard)
		std::vector<QuestGuardGenDef> questGuards;   ///< gardes d'infiltration (lot 3 bis, shard)
		/// Lot 4 (10/12/2026) — repères de quête supplémentaires livrés au client
		/// (quest_poi.json) : clé = cible d'étape (ex. "operation:<opération>:<mission>"),
		/// valeur = position où le suivi doit mener le joueur. Rien de secret ne s'y met.
		std::vector<std::pair<std::string, Vec2>> questPoiExtras;
		/// v1.0.141 — le canal A (neige) du splat de la cellule est rendu en cristal bleu
		/// là où la roche domine aussi (rocher de l'Oracle) : zone.json
		/// `render.terrain.crystal_layer` (terrain.frag, client).
		bool crystalLayer = false;
		bool hasSea = false;          ///< une partie de la cellule est sous la mer
		/// PORTAL.2 — vignette publiée pour le portail web (une par ville du lore ou
		/// lieu remarquable de la cellule, sans secrets) ; lue par WriteGlobalOutputs
		/// pour l'index de la galerie.
		struct PortalVignette
		{
			std::string id, name, kind, description;
			std::string file;   ///< nom du fichier dans <portal-out>/places/
			Vec2 center;        ///< centre monde (m)
			bool city = false;  ///< ville (sinon lieu)
		};
		std::vector<PortalVignette> portalVignettes;

		/// Réglages `world.*` importés (brouillard, props, DOF…) recopiés dans zone.json.
		tools::zone_builder::JsonValue importedWorldConfig;
		/// Lignes de respawn importées (déjà au format serveur, zone id corrigé ;
		/// v1.0.114 : un cimetière porte une faction, '-' au besoin, puis `gy=<id>`).
		std::vector<std::string> importedRespawnLines;
		/// v1.0.111 — cimetière isolé (sans ville) posé par BuildSettlements quand la
		/// cellule n'en a aucun et que `graveyards.fill_empty_cells` est vrai.
		bool hasIsolatedGraveyard = false;
		Vec2 isolatedGraveyard;

		GenReport report;

		/// Cellule du lore contenant le point ; false hors grille du master.
		bool CellAt(Vec2 p, int& n, int& e) const;
		/// Altitude terrain bilinéaire courante.
		double HeightAt(Vec2 p) const { return SampleBilinear(height, p.x, p.z); }
		/// Pente locale en degrés (différences finies sur la heightmap).
		double SlopeDegAt(Vec2 p) const;
		/// Le point est-il sous l'eau (mer, lac, lit de rivière) ?
		bool IsWater(Vec2 p) const;
		/// Le point est-il dans la cellule, à \p marginM du bord au moins ?
		bool InPlayableBounds(Vec2 p, double marginM = 64.0) const;
		/// Vrai si le point appartient à CETTE cellule (bord min inclus, max exclu) :
		/// un objet n'est écrit que par une seule cellule.
		bool OwnsPoint(Vec2 p) const;

		/// Marque un disque comme occupé dans la grille fine d'occupation.
		void Occupy(Vec2 c, double radius);
		/// Vrai si le disque recouvre une zone déjà occupée.
		bool IsOccupied(Vec2 c, double radius) const;
		/// Rectangle orienté (demi-dimensions hx en X local, hz en Z local, yaw en
		/// degrés, convention RotateY du moteur) : marquage / test d'occupation.
		void OccupyRect(Vec2 c, double hx, double hz, double yawDeg);
		bool IsOccupiedRect(Vec2 c, double hx, double hz, double yawDeg) const;

		const CityDef* FindCity(const std::string& id) const;
		void Warn(const std::string& msg) { report.warnings.push_back(cellName + " : " + msg); }
	};

	// ---- Étapes du pipeline (une par fichier .cpp) ----------------------------
	/// Charge et valide le master (+ résolution des cellules). WorldMaster.cpp
	/// Clés ajoutées sur la branche carte v1.0.72-v1.0.107 : `reliefs` (colline,
	/// crevasse, massif, gouffre avec altitudes absolues précalculées), `position`
	/// manuelle des villes et POI (≤ 4300 m par axe, refusée pour une ville de relief
	/// sauf gouffre), `offset_x_m` / `offset_z_m` des POI, `secret` des villes (interdit
	/// pour une ville de départ) et des POI (v1.0.110, interdit pour un portail relié),
	/// `lore_roads` (extrémité secrète refusée) (validation stricte : id unique, type
	/// road | imperial_road | path, extrémité connue ou vide, cases dans la grille).
	/// \return false + \p err au premier défaut (aucune sortie écrite).
	bool LoadWorldMaster(const std::string& contentRoot, const std::string& worldId,
		WorldMaster& out, std::string& err);

	// Couche macro (une fois).
	/// Grille grossière, sites des villes/POI, lacs. Terrain.cpp
	/// Une ville ou un POI à position manuelle (`position` du master, v1.0.95) est
	/// posé exactement à cette position ; les autres gardent la règle historique.
	void BuildMacroTerrain(GlobalWorld& g);
	/// Rivières (descente sur la grille grossière remplie). Terrain.cpp
	void BuildMacroRivers(GlobalWorld& g);
	/// Réseau routier inter-villes + profils en long. Roads.cpp
	/// v1.0.105 : avec `lore_roads` au master, les routes du lore sont tracées case
	/// par case (g.roads) ; le réseau du générateur (g.generatorRoads) ne garde que
	/// les routes des corridors de départ sans équivalent au lore.
	void BuildMacroRoads(GlobalWorld& g);

	// Par cellule.
	/// Initialise le contexte d'une cellule (cadrage, éléments globaux recoupant
	/// la cellule). WorldGen.cpp
	void InitCell(World& w, const GlobalWorld& g, engine::world::cells::CellCoord c);
	/// Lieux procéduraux (hameaux, fermes, camps, ruines, mines). Places.cpp
	/// Mine posée d'abord au fond d'une crevasse (v1.0.72) ; aucun lieu dans un
	/// gouffre ni sa galerie (v1.0.107) ; une ville secrète n'influence le peuple des
	/// lieux que dans sa propre cellule ; mines de la Légion (race `demons`) aux Enfers.
	/// Effet de bord : remplit les lieux de \p w.
	void BuildPlaces(World& w);
	/// Altitude de base + biome de la cellule, puis comblement des cuvettes
	/// intérieures sous le niveau de la mer (EAU.5). Terrain.cpp
	void BuildCellTerrain(World& w);
	/// EAU.5 — Comble les cuvettes isolées sous la mer de la cellule
	/// (FillLandlockedSea, relevées à mer + 0,5 m) puis recalcule hasSea.
	/// Appelée après le relief de base, puis après les routes (déblais). Terrain.cpp
	void FillSeaPockets(World& w);
	/// EAU.5 — Comble les cuvettes sous \p seaLevel qui ne communiquent pas avec
	/// la mer : la nappe de la mer couvre toute la cellule, une cuvette isolée
	/// y faisait apparaître une « mare de mer » (eau de mer, écume) en pleine
	/// terre. Une cuvette communique avec la mer si elle touche, par des
	/// échantillons sous la mer (voisinage 4), un échantillon de biome marin
	/// (' ' ou '-') ou le bord de la grille (prudence : la mer peut être dans
	/// la cellule voisine). Les autres sont relevées à \p fillY.
	/// \param biome même cadrage que \p height ; vide = seul le bord compte.
	/// \param riverDist playtest FEY-13 (22/12/2026) : distance au lit des cours d'eau (même
	///        cadrage, CarveWater) ; un échantillon DANS un lit (< 0,5 m) n'est jamais relevé : une
	///        rivière qui coule au niveau de la mer loin de la côte (Feyhin) a son lit sous la mer,
	///        le combler le mettait au-dessus de l'eau (lit de sable sec). nullptr ou vide = sans effet.
	/// \param seaConnected si non nul, reçoit le nombre d'échantillons reliés à la mer, lits exclus.
	/// \return nombre d'échantillons relevés.
	size_t FillLandlockedSea(Grid<double>& height, const Grid<char>& biome, double seaLevel, double fillY,
		const Grid<float>* riverDist = nullptr, size_t* seaConnected = nullptr);
	/// EAU.5 — Rayon (m) du polygone du lac dans la direction \p angleRad
	/// (atan2(dz, dx)) : interpolation entre les sommets, posés à angles
	/// réguliers par BuildMacroTerrain. Sans polygone : radiusM.
	double LakeRadiusAt(const Lake& lake, double angleRad);
	/// EAU.5 — Niveau d'eau d'un lac (m) : moyenne du relief − 0,8 m (ancienne
	/// règle), mais jamais plus haut que le BAS de sa rive (15e centile du relief
	/// de base, 10 m au-delà du polygone) − 0,3 m : un lac à flanc de pente n'est
	/// plus « perché » (il aurait fallu une digue de dizaines de mètres). Au moins
	/// 0,5 m au-dessus de la mer. Fonction pure (raccord exact entre cellules).
	/// \param meanHeight moyenne du relief de base sur le disque du lac.
	double LakeWaterLevel(const WorldMaster& m, const Lake& lake, double meanHeight);
	/// EAU.5 — Creuse la cuvette du lac et façonne ses rives d'après le
	/// POLYGONE (et non plus un cercle) : le fond est sous l'eau dans le
	/// polygone, sauf une bande de 6 m où il remonte jusqu'à 0,3 m au-dessus de
	/// l'eau au ras du bord (le bord de la nappe reste enfoui sous la rive). Un
	/// relief plus bas (lac à flanc de pente) est relevé en digue naturelle
	/// (crête de 8 m, puis pente ≈ 19°) : la nappe ne déborde plus en « plaque » au-dessus du vide.
	/// \param riverDist distance aux lits de rivière (m) ; la digue n'est pas
	///        élevée à moins de 12 m d'un lit (une rivière qui sort du lac
	///        resterait sinon barrée). Grille vide = aucune rivière.
	/// \param floorY fond minimal (m) : niveau de la mer + 0,1 (la nappe de la
	///        mer d'une cellule côtière apparaîtrait sinon sous l'eau du lac).
	/// \param urban emprise urbaine (≠ 0 : plateau jamais retouché hors du lac).
	///        Grille vide = aucune.
	void CarveLake(Grid<double>& height, const Grid<float>& riverDist, const Grid<uint8_t>& urban, const Lake& lake, double floorY);
	/// Plateaux urbains. Terrain.cpp
	void FlattenSettlements(World& w);
	/// Rivières et lacs (creusement, carte de distance). Terrain.cpp
	void CarveWater(World& w);
	/// Routes globales découpées + chemins locaux, aplanissement. Roads.cpp
	void ApplyRoads(World& w);

	/// Lot carte v1.0.129 — PONTS : à chaque traversée d'un cours d'eau par une route de la
	/// cellule, pose un pont en décor (scatter.bin) au-dessus du lit laissé ouvert par
	/// FlattenRoads : tablier de dalles 2 m (Floor_Brick pour une route, Floor_WoodDark pour un
	/// sentier : dessus marchable via collision/building_pieces.json), parapets de pierre
	/// (Wall_UnevenBrick_Straight réduit) ou garde-corps de bois (Prop_WoodenFence_Single), et
	/// arches de pierre sous le tablier (Wall_Arch) jusqu'à l'eau pour un pont de route.
	/// Le tablier suit le profil en long de la route (au-dessus de l'eau, ComputeProfile).
	/// Effet de bord : w.scatter, occupation fine (w.Occupy), w.report.bridges.
	/// À appeler après ApplyRoads et BuildSettlements (hauteurs définitives), avant la végétation.
	void BuildBridges(World& w);
	/// Poteaux indicateurs aux carrefours (atelier décors T2). Cf. Roads.cpp.
	void PlaceSignposts(World& w);
	/// Playtest LUM-01 / PAN-01 (20/12/2026) — ÉCLAIRAGE DES LOCALITÉS : torches murales à la porte
	/// des maisons, braseros autour de la place, feu sous le chaudron des hameaux et villages,
	/// torches sur perche le long des routes aux abords (150 m), lanterne et flèches nommées sur
	/// chaque poteau indicateur. Toutes les flammes, sauf celle du chaudron, ne brûlent que la
	/// nuit. À appeler après PlaceSignposts (les poteaux existent). Cf. Lighting.cpp.
	void LightSettlements(World& w);
	/// Playtest FAL-02 (20/12/2026 soir) — rochers et blocs éboulés au pied des falaises de
	/// craie de la cellule (FalaiseFootAt). Landmarks.cpp
	void BuildCliffScree(World& w);

	/// Lot carte v1.0.132 — LIEUX BÂTIS : forme générée des POI de genre tour (ronde ; Tour
	/// Carrée de la Lune Noire : carrée, 24 étages), phare (tour + feu), chateau (enceinte,
	/// tours d'angle, donjon, logis, cour, douves sèches), cascade (trois vasques en gradins) et
	/// pont (ravine et pont de pierre ou de bois). État `ruine` du POI : pans manquants, sans
	/// toit. Effet de bord : w.scatter, w.lakes (vasques), w.height (douves, terrasses, ravine),
	/// w.pointLights (feu des phares), occupation, w.report.landmarks. Après les agglomérations.
	void BuildLandmarks(World& w);
	/// v1.0.135 — PETITS LIEUX DE DÉCOR sur les terres ouvertes (~1 par 1,5 km²) : cercles
	/// de pierres levées, ruines, campements abandonnés, champs clôturés. Treillis global
	/// déterministe, loin des routes, villes, eaux et reliefs posés. Effet de bord :
	/// w.scatter, occupation, w.report.microLandmarks. Après les ponts, avant la forêt.
	void BuildMicroLandmarks(World& w);
	/// v1.0.149 — lieux bâtis de la LUNE (Lune.cpp) : arche de la Terrasse des Vers (portail
	/// vers la Tour Carrée, piliers d'ocre, aire de pose des vers, vortex vert), palais de la Lune
	/// Noire (salle du trône, cœur des prières, bibliothèque et archives, réfectoire), serres,
	/// quartier des Légions, obélisques, nid des vers (rencontre forte), belvédère ; petits lieux
	/// lunaires tous les ≈ 600 m. Sans effet hors de la Lune. Effet de bord : w.scatter,
	/// w.pointLights, w.vortices, w.spawners, arrivées des portails (PoiDef::arrival).
	void BuildLunarLandmarks(World& w);
	/// v1.0.149 — arche au cœur de la Tour Carrée (portail vers la Lune) : arche gothique au
	/// centre du rez-de-chaussée, face à la porte (\p doorDir), vortex vert (terne pour qui ne
	/// remplit pas les conditions du portail), lueur ; arrivée posée entre l'arche et la porte.
	/// Effet de bord : w.scatter, w.pointLights, w.vortices, \p p.arrival.
	void BuildTowerArchPortal(World& w, PoiDef& p, Vec2 doorDir);
	/// Rues, lots, bâtiments, remparts, mobilier, graphe PNJ. Settlements.cpp
	/// Champs clôturés hors les murs, état `reconstruction` ; v1.0.107 : torches,
	/// éboulis, lumières (w.pointLights) et zone sombre (w.ambianceZones) des gouffres ;
	/// v1.0.111 : pas de cimetière pour un hameau de `graveyards.without_graveyard`,
	/// cimetière isolé dans une cellule qui n'en a aucun (`fill_empty_cells`).
	/// Effet de bord : w.scatter, bâtiments, occupation fine de la cellule.
	void BuildSettlements(World& w);
	/// v1.0.136 — Camp de l'Oracle bâti selon le plan (ville de `layout` « oracle »), appelé par
	/// BuildSettlements à la place de la mise en page générique : plaine aplanie, rocher
	/// octogonal à facettes sculpté dans le terrain, 8 escaliers blancs et portes fermées,
	/// 5 tentes pyramidales, océan de tentes en anneaux, menhirs bleus, chemin du sud-ouest
	/// bordé d'échoppes, services en tentes et étals (auberge, potions, armes, armures, temple,
	/// cimetière, 5 écuries), lumières bleues. Routes arrêtées au chemin de ronde du pied du
	/// rocher. Aucun bâtiment (buildings.bin). \param c ville (son rayon devient celui de la
	/// plaine, 650 m) ; \param L mise en page à remplir (graphe PNJ, étals, auberge, cimetière,
	/// entrées des tentes). Effet de bord : w.height, w.paint, w.urban, w.roads, w.roadDist,
	/// w.scatter, w.pointLights, occupation. Oracle.cpp
	/// v1.0.141 : salles intérieures (salle de l'Oracle, salle des Échos) creusées dans le
	/// rocher, coque de cristal, grandes portes, passages conditionnels (w.passages), PNJ de
	/// quête (w.interactables), raid (w.spawners), zones d'ambiance, couche de cristal.
	void BuildOracleCamp(World& w, CityDef& c, SettlementLayout& L);
	/// Lot 3 (08/12/2026) — champ des épreuves du camp de l'Oracle (OracleTrials.cpp) : terrain
	/// de quêtes posé sur la plaine au-delà des tentes, dans le premier secteur libre en tournant
	/// à partir du chemin du sud-ouest (\p mainAngleRad, radians). Pose le Maître des épreuves,
	/// les points et objets de quête, un levier et son coffre, une fosse et un autel. Avertit
	/// (w.Warn) si aucun secteur n'est libre. Effets de bord : w.interactables, w.scatter,
	/// w.questSpots, w.mechanisms, w.spawners, w.pointLights, occupation.
	void BuildOracleTrialGround(World& w, const CityDef& c, double mainAngleRad);
	/// v1.0.146 — salle des Échos (raid de l'Oracle), cellule de la carte instanciée
	/// « interieurs » (mise en page « salle_echos »). 07/12/2026 : donjon de six sections et
	/// d'une arène creusés dans une masse de roche (OracleEchoHall.cpp, docs/world/SALLE_DES_ECHOS.md) :
	/// relief, décor, créatures (w.spawners), objets à deux états (w.mechanisms), passages,
	/// arrivée (w.instanceEntries) et deux sorties. Avertit si un objet n'est pas sur un sol plat.
	void BuildOracleEchoHall(World& w, CityDef& c, SettlementLayout& L);
	/// Rayon (m) du chemin de ronde du Camp de l'Oracle : les routes s'y arrêtent, sur le
	/// terrain (BuildOracleCamp) comme sur la carte (BuildMapFeatures). v1.0.136.
	inline constexpr double kOracleRoadStopM = 215.0;
	/// 13/12/2026 (playtest ORA-17) — point d'arrivée d'une téléportation vers le Camp de
	/// l'Oracle (`/tp oracle`, annuaire des lieux du shard) : sur le dallage de la salle de
	/// l'Oracle, entre le bord du dais et le pied du grand escalier, sur l'axe de la porte
	/// sud-ouest. Le centre de la ville est celui du trou du dais (on y tombait).
	/// \param rockCenter centre du rocher (= centre de la ville de mise en page « oracle »).
	/// \return position monde (x, z) ; l'altitude reste celle du sol. Oracle.cpp
	Vec2 OracleHallArrival(Vec2 rockCenter);
	/// v1.0.143 — Magistrya, ville-tour (mise en page `layout: "ville_tour"`, relief `pic`) :
	/// remplace l'agglomération générique. Sculpte l'aiguille dans la heightmap (socle au ras du
	/// lac, rocher en retrait de l'enveloppe), pose les bâtiments empilés (façades, flancs, toits
	/// d'ardoise, tourelles), les cages d'escalier (volées, paliers, parapets, portes et torches,
	/// plafonds), le dallage du sommet, le ponton de bois (garde-corps solides, gibets et poteau
	/// indicateur à la rive), le chemin pavé jusqu'à l'ancre des routes, l'écurie de la rive
	/// (v1.0.148), les geôles voûtées du socle (service prison), les ÉCHOPPES des paliers (une par
	/// service, en trois bandes de hauteur, auberge au milieu de la tour : stallFronts,
	/// stallFrontY, stallFacePoints, innDoor, innDoorY ; v1.0.148), le cimetière (sur la rive),
	/// le graphe 3D des PNJ (logis des paliers : homeDoors, homeDoorY, homeDoorNode) et le défi
	/// du plongeoir (w.jumpChallenges, v1.0.148). Le palais du sommet et son plongeoir sont bâtis
	/// par BuildLandmarks (POI de genre « palais »). \param c ville (son rayon devient SocleR()).
	/// \param firstBuilding inutilisé depuis la v1.0.148 (plus d'enseigne sur un bâtiment).
	/// Effet de bord : w.height, w.paint, w.urban, w.roads, w.roadDist, w.scatter,
	/// w.pointLights, w.jumpChallenges, occupation. Settlements.cpp
	void BuildTowerCity(World& w, CityDef& c, SettlementLayout& L, size_t firstBuilding);
	/// Arbres, sous-bois, rochers, herbes. Vegetation.cpp
	/// Aux Enfers (v1.0.83) : seulement arbres morts et rochers (ni herbe, ni fleur,
	/// ni broussaille). Effet de bord : remplit w.scatter.
	void BuildVegetation(World& w);
	/// Roseaux des rives (lacs, rivières) et nénuphars des lacs (atelier décors, BD T1).
	/// Effet de bord : w.scatter. Royaumes seulement.
	void BuildShoreVegetation(World& w);
	/// FORET.1 — carte de densité des forêts et lisières (codes T, R, L, t de la
	/// couverture effective), exclusions comprises : eau, routes, bâti et champs
	/// (grille d'occupation), emprise urbaine, pentes, neige. Le client y pose les
	/// arbres de remplissage (src/shared/world/instances/ForestMask.h).
	/// Effet de bord : remplit w.forestMask. À appeler après BuildSettlements et
	/// avant BuildVegetation (les rochers posés ensuite n'y creusent pas de trous).
	/// Aux Enfers (v1.0.83) : carte vide (aucune forêt de remplissage).
	void BuildForestMask(World& w);
	/// Vrai si un code de couverture effective est une forêt dont les arbres sont
	/// posés par le client (carte de densité) au lieu de scatter.bin.
	bool IsFillerForestCode(char code);
	/// Spawners PNJ/créatures, respawns, départs, interactibles. Population.cpp
	/// Un cimetière neutre et une auberge par ville (secrète comprise) dans
	/// respawn_points.txt, plus le cimetière isolé de la cellule (v1.0.111) ; ni faune ni monstre dans un gouffre et sa galerie (v1.0.107).
	/// Effet de bord : remplit les spawners et points de réapparition de \p w.
	void BuildPopulation(World& w);
	/// Import du contenu historique (si la ville d'ancrage est dans la cellule). Population.cpp
	bool ImportLegacyContent(World& w, std::string& err);
	/// v1.0.124 — pontons des lignes maritimes (master `sea_lines`) dont la case est CETTE
	/// cellule : point de terre ferme au bord de la mer (mer à 20-70 m, pente < 18°, libre),
	/// au plus près de la ville desservie, dont le quai (30 m au large) rejoint la pleine mer
	/// en ligne droite (v1.0.125 : jamais une mare ni une lagune fermée) ; y pose le PNJ capitaine (interactible, dialogue
	/// `capitaine_port_<ligne>_<escale>`, v1.0.125) et note le ponton et le quai (w.seaPontons, écrits ensuite
	/// dans world/<monde>/sea_lines.json). Après BuildSettlements, avant la végétation.
	/// Effet de bord : w.interactables, w.seaPontons, grille d'occupation. Population.cpp
	void BuildSeaPontons(World& w);
	/// v1.0.125 — nœud de pleine mer (g.openSea) le plus proche de \p p, à \p radiusM au plus.
	/// \return false si aucun (ou si g.openSea n'est pas encore calculé). SeaRoutes.cpp
	bool NearestOpenSea(const GlobalWorld& g, Vec2 p, double radiusM, Vec2& out);
	/// v1.0.125 — trajets MACRO des bateaux : pour chaque étape des lignes maritimes, plus
	/// court chemin en mer (grille grossière, 3 m de fond au moins, large préféré) entre les
	/// eaux les plus proches des deux villes. Remplit g.seaRoutes (avertissement si une étape
	/// n'a pas de chemin). Après BuildMacroRoads. SeaRoutes.cpp
	void BuildMacroSeaRoutes(GlobalWorld& g);
	/// v1.0.125 — ajoute à \p ids les cellules traversées par g.seaRoutes (et leurs voisines à
	/// moins de 1,5 km du trajet), dans l'ordre de parcours ; elles deviennent « villages
	/// seulement » (g.master.graveyardVillageOnlyCells : ni cimetière isolé ni de hameau).
	/// Génération complète seulement. \return nombre de cellules ajoutées. SeaRoutes.cpp
	size_t AddSeaRouteCells(GlobalWorld& g, std::vector<std::string>& ids);
	/// v1.0.125 — quais (30 m au large de chaque ponton) et trajets définitifs des bateaux
	/// de quai à quai, restreints aux cellules générées \p cells, simplifiés en lignes
	/// droites qui restent en mer (g.seaDocks, g.seaLegs, écrits dans sea_lines.json).
	/// \param complete génération complète : une étape sans trajet est une erreur (\p err) ;
	///        sinon un avertissement. Après la génération des cellules (pontons connus). SeaRoutes.cpp
	bool BuildSeaLegPaths(GlobalWorld& g, const std::vector<World*>& cells, bool complete, std::string& err);
	/// v1.0.114 — identifiant stable du \p index-ième cimetière (0, 1, …) des lignes de
	/// respawn importées de la cellule : id de la ville d'ancrage (`imports.anchor_city`),
	/// puis `<ancrage>_2`, `<ancrage>_3`… ; `import_<cellule>_<n>` sans ville d'ancrage.
	/// Déterministe (ne dépend que du master, de la cellule et de l'ordre du fichier).
	std::string ImportedGraveyardId(const World& w, int index);
	/// v1.0.114 — réécrit une ligne de cimetière importée au format courant : jetons
	/// optionnels conservés (faction, rayon neutre), faction '-' ajoutée si absente (un
	/// ancien parseur lirait sinon l'identifiant comme faction), ancien `gy=` retiré,
	/// puis ` gy=<id>` ajouté en dernier. \param rest jetons après « x y z » (avec espace
	/// initial ou vide). \return la suite de la ligne à concaténer après « x y z ».
	std::string GraveyardLineTail(const std::string& rest, const std::string& graveyardId);
	/// v1.0.114 — texte complet de zones/<c>/respawn_points.txt (en-tête, lignes
	/// importées, puis cimetières et auberges générés ; jeton final `gy=<id>` pour
	/// chaque cimetière). Pur : utilisé par WriteCellOutputs et par les tests.
	std::string RespawnPointsText(const World& w);
	/// SND.4 — côté de la grille de biomes exportée dans zone.json (40 → blocs de 250 m).
	inline constexpr int kBiomeGridSize = 40;
	/// SND.4 — codes de biome du lore (grid.legend) échantillonnés au centre de
	/// chaque bloc de la cellule ; ligne 0 = Z minimal. À appeler avant la
	/// libération de w.biome. Output.cpp
	std::string BuildBiomeGrid(const World& w, int size);
	/// Écriture des sorties d'une cellule. Output.cpp
	/// Effet de bord : écrit zones/<c>/ et instances/zone_<c>/ (sauf dryRun) ; v1.0.107 :
	/// `world.point_lights` et `world.ambiance_zones` du zone.json pour un gouffre
	/// (clés absentes ailleurs ; lues par le client depuis v1.0.118).
	/// \return false + \p err si une écriture échoue.
	bool WriteCellOutputs(World& w, std::string& err);
	/// Test (v1.0.112) : nombre d'échantillons du splat (centres de texels pris tous
	/// les \p stride texels, et leurs 4 voisins à ±60 m) dont le biome lu dans la
	/// grille précalculée (SplatBiomeGrid) diffère du calcul direct. 0 attendu.
	/// \p w : cellule initialisée (InitCell suffit). Output.cpp
	size_t CountSplatBiomeGridMismatches(const World& w, int stride);
	/// Écriture des sorties globales (lieux, carte, départs, POI de quêtes). Output.cpp
	/// v1.0.83 : palette infernale de la carte des Enfers ; v1.0.107 : une ville
	/// secrète est absente de `cities` de places.json, de la carte du continent et de
	/// map_features.bin ; v1.0.110 : villes ET lieux secrets écrits dans
	/// `secret_places.json` (réservé au serveur, retiré du paquet client), plus de
	/// `secret_cities` dans places.json ; le fichier est supprimé s'il n'y a aucun
	/// secret. Effet de bord : écrit world/<monde>/ (sauf dryRun).
	/// \return false + \p err si une écriture échoue.
	/// Playtest LHY-02 (19/12/2026) — point d'arrivée brut d'une téléportation vers la ville \p c
	/// (Oracle : dallage de la salle ; ville-tour : place du socle ; ville en gradins : replat
	/// au-delà du pied de l'escalier ; ville ordinaire : 3,5 m à l'est du centre). Faux si la ville
	/// n'a pas de point dédié (on arrive alors à son centre).
	bool CityTeleportArrival(const CityDef& c, Vec2& out);
	/// Playtest LHY-02 (19/12/2026) — pour chaque ville en gradins ou ordinaire de la cellule,
	/// déplace son point d'arrivée brut vers le sol libre le plus proche (3 m dégagés autour : hors bâtiment et décor,
	/// eau et pente > 28°, spirale de 2 m en 2 m jusqu'à 40 m) et le range dans w.freeArrivals.
	/// À appeler après BuildPopulation, avant la libération de la grille d'occupation.
	void ComputeFreeArrivals(World& w);
	bool WriteGlobalOutputs(GlobalWorld& g, const std::vector<World*>& cells, std::string& err);

	/// Aperçu rapide du continent (option --preview-map, lot carte v1.0.128) : rend la couche
	/// MACRO seule (relief ombré, biomes, rivières, lacs, routes, villes) dans un PNG \p sizePx²,
	/// sans générer aucune cellule (≈ 30 s au lieu d'une heure et de ~50 Go). Sert à juger le
	/// monde d'un coup d'œil (relief, tracé des routes et des rivières) avant une génération complète.
	/// \param path   fichier PNG écrit (chemin libre, hors de game/data de préférence)
	/// \param sizePx côté de l'image en pixels (borné à [512, 8192])
	/// Effet de bord : écrit le fichier ; ne touche pas aux sorties du monde.
	bool WriteMapPreview(const GlobalWorld& g, const std::string& path, int sizePx, std::string& err);
	/// PORTAL.2 — vues de dessus détaillées (PNG) des villes du lore et des lieux
	/// remarquables de la cellule, pour la galerie du portail web : relief ombré,
	/// eau, routes et rues, forêts, arbres et bâtiments. Jamais de ville ni de lieu
	/// secret. À appeler APRÈS WriteCellOutputs et AVANT la libération des grilles
	/// (height, biome, roadDist, riverDist, urban, scatter). Output.cpp
	/// \param dir dossier <portal-out>/places (hors de game/data)
	/// Effet de bord : écrit les PNG ; remplit w.portalVignettes.
	/// Thread : une cellule par appel ; plusieurs cellules peuvent tourner en parallèle.
	bool WritePortalVignettes(World& w, const std::string& dir, std::string& err);
	/// FIX.12 — tracés de la carte du monde (world/<w>/map_features.bin) : routes
	/// inter-villes (g.roads), chemins locaux des cellules (Road::path), rues des
	/// agglomérations (arêtes du graphe SettlementLayout) et emprises des
	/// bâtiments. Polylignes allégées (pas ≥ 10 m). Pur (aucune écriture). Output.cpp
	engine::world::mapfeatures::MapFeatures BuildMapFeatures(const GlobalWorld& g, const std::vector<World*>& cells);
	/// Modèles de maisons paramétriques (bibliothèque buildings/templates). Output.cpp
	bool WriteHouseTemplates(const std::string& outputRoot, GenReport& report, std::string& err);

	/// Ajoute à \p ids les cellules des routes reliant les villes de départ
	/// (`connect_start_cities`, cf. WorldMaster). Nécessite g.cities (sites) et
	/// le réseau du générateur g.generatorRoads (BuildMacroRoads ; g.roads s'il est
	/// vide, ex. tests qui posent leurs routes à la main). WorldGen.cpp
	/// v1.0.128 : sans effet si `connect_start_cities` est faux (cas des Royaumes : les cases
	/// des anciens corridors sont listées dans generated_cells).
	void AddStartCorridors(GlobalWorld& g, std::vector<std::string>& ids);
	/// Routes de \p roads qui relient les villes de départ (arbre couvrant « au plus
	/// près » par la route, chemins locaux exclus), dans l'ordre de parcours.
	/// \param warn  signale (g.Warn) les villes de départ injoignables.
	/// Déterministe ; ne modifie g que par les avertissements. WorldGen.cpp
	std::vector<size_t> StartCorridorRoads(GlobalWorld& g, const std::vector<Road>& roads, bool warn);
	/// Cellules (identifiants du lore) traversées par les routes \p chosen de
	/// \p roads, + la voisine quand la route passe à moins de corridor_margin_m de
	/// la frontière ; ajoutées à \p ids (sans doublon, ordre de parcours).
	/// \return nombre de cellules ajoutées. WorldGen.cpp
	size_t AddCorridorCells(const GlobalWorld& g, const std::vector<Road>& roads,
		const std::vector<size_t>& chosen, std::vector<std::string>& ids);

	/// Décode un identifiant de cellule "N003_W009" → (n, e). WorldMaster.cpp
	bool ParseCellId(const std::string& id, int& n, int& e);

	/// Distance d'un point à un segment (plan XZ).
	double DistPointSegment(Vec2 p, Vec2 a, Vec2 b, double* outT = nullptr);

	/// v1.0.131 — point visé (m, global) dans la case (n, e) d'un tracé de route du lore : à ±3 km
	/// du centre (tirage déterministe : graine, case), le centre pour une case d'eau. Partagé
	/// par le tracé des routes (Roads.cpp) et les cols de montagne (Terrain.cpp, PassAt).
	Vec2 JitteredCellPoint(const WorldMaster& m, int n, int e);
	/// Lissage de Chaikin / rééchantillonnage d'une polyligne. Terrain.cpp
	std::vector<Vec2> SmoothPolyline(const std::vector<Vec2>& in, int iterations);
	std::vector<Vec2> ResamplePolyline(const std::vector<Vec2>& in, double stepM);
}
