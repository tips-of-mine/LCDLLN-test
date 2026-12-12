#pragma once

// tools/world_gen — BOÎTE À OUTILS de construction de carte (demande du 06/12/2026).
//
// Bibliothèque commune de POSE : tout ce qu'un lieu (ville, donjon, salle instanciée,
// camp) pose dans une cellule passe par ces fonctions, au lieu d'aides privées recopiées
// dans chaque fichier (Oracle.cpp, Settlements.cpp…). Trois étages :
//
//   1. Primitives   : PlaceProp, PlaceLight, PlaceVortex, PlacePassage, PlaceBlocker*.
//                     Elles n'écrivent que dans le World de la cellule (w.scatter,
//                     w.pointLights, w.vortices, w.passages, w.blockers) : aucun format
//                     nouveau, sauf world.blockers du zone.json (additif, client seul).
//   2. Outils composés : PlaceQuestEntrance / PlaceRaidEntrance / PlaceInstanceExit
//                     (vortex + passage + arrivée en un appel), PlaceStairFlight (volée
//                     d'escalier calculée entre deux altitudes, garde-corps invisibles).
//   4. Kits         : plans d'ambiance (cellule de geôle, poste de question…) faits d'outils
//                     du catalogue, posés d'un appel dans le repère d'une pièce.
//   3. Catalogue    : objets nommés (« chaise », « fontaine », « brasero_colonne »…) avec
//                     leurs réglages par défaut (mesh, collision, distance d'affichage,
//                     lumière attachée). Place(w, "id", …) pose un objet du catalogue.
//
// Mode d'emploi, liste des outils et façon d'en ajouter : docs/world/BOITE_A_OUTILS.md
// (les tests vérifient que chaque identifiant du catalogue y figure et que son mesh existe).
//
// Thread : les cellules se génèrent en parallèle ; ces fonctions ne touchent que le World
// passé en argument (le cache des boîtes de mesh est protégé par un mutex).

#include "WorldGenContext.h"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace tools::world_gen::toolbox
{
	// ---------------------------------------------------------------------------------
	// Constantes partagées (bits de ScatterInstance::flags, classes de distance)
	// ---------------------------------------------------------------------------------

	constexpr uint8_t kSolid = 1u;    ///< bloque le déplacement (collision)
	constexpr uint8_t kPiece = 2u;    ///< collision par le catalogue de pièces (collision/building_pieces.json)
	constexpr uint8_t kOccluder = 4u; ///< occulteur caméra (fondu d'occlusion autorisé)

	constexpr uint8_t kCullFar = 0u;    ///< visible de loin : arbres, bâti, grands rochers
	constexpr uint8_t kCullMedium = 1u; ///< distance moyenne : mobilier d'extérieur, rochers
	constexpr uint8_t kCullNear = 2u;   ///< petit objet : vaisselle, livres, bougies

	/// Lacet (degrés) qui tourne l'axe -Z local d'un mesh vers la direction \p f.
	double YawFacing(Vec2 f);
	/// Lacet (degrés) qui aligne l'axe +X local d'un mesh sur la direction \p d.
	double YawAlong(Vec2 d);

	// ---------------------------------------------------------------------------------
	// Mesures de mesh
	// ---------------------------------------------------------------------------------

	/// Boîte locale (Y et Z, m) d'un mesh de meshes/props/, lue dans les accesseurs POSITION
	/// de son glTF. Boîte nulle si le fichier est illisible.
	struct MeshBoxYZ { double minY = 0.0, maxY = 0.0, minZ = 0.0, maxZ = 0.0; };

	/// \param mesh nom sans dossier ni extension (ex. "Chair_1").
	/// Résultat mis en cache (protégé par mutex : appelable depuis plusieurs cellules).
	MeshBoxYZ MeshLocalYZ(const World& w, const std::string& mesh);

	/// Décalage vertical à écrire dans scatter.bin pour que le PIVOT d'un décor soit à
	/// \p yPivot mètres au-dessus du sol : le client pose le point le plus BAS du mesh orienté
	/// sur le sol, puis ajoute yOffset.
	/// \param tiltDeg inclinaison autour de X local (y' = y·cos t − z·sin t)
	/// \param scale   échelle uniforme de l'instance
	double PivotYOffset(const World& w, const std::string& mesh, double tiltDeg, double scale, double yPivot);

	// ---------------------------------------------------------------------------------
	// 1. Primitives
	// ---------------------------------------------------------------------------------

	/// Pose un décor de meshes/props/.
	/// \param mesh        nom sans dossier ni extension
	/// \param flags       kSolid | kPiece | kOccluder
	/// \param cull        kCullFar / kCullMedium / kCullNear
	/// \param collisionR  rayon de collision (m) ; 0 = empreinte automatique du mesh
	/// \param yOffset     décalage vertical au-dessus du sol (m)
	/// \param tiltDeg     inclinaison autour de X local (degrés)
	/// \return indice de l'instance dans w.scatter. Effet de bord : w.scatter.
	size_t PlaceProp(World& w, const std::string& mesh, Vec2 p, double yawDeg, double scale, uint8_t flags,
		uint8_t cull, double collisionR = 0.0, double yOffset = 0.0, double tiltDeg = 0.0);

	/// Pose une lumière ponctuelle.
	/// \param y         altitude ABSOLUE de la source (m)
	/// \param type      "streetlamp" (fixe) ou "torch" (flamme vacillante)
	/// \param autoNight vrai : allumée la nuit seulement
	/// Effet de bord : w.pointLights.
	void PlaceLight(World& w, const std::string& id, Vec2 p, double y, double radiusM, double intensity,
		double r, double g, double b, const char* type = "streetlamp", bool autoNight = false);

	/// Pose un vortex de portail (repère visuel, sans collision) : disque face à \p facing,
	/// au sol à \p groundY. \p quests : conditions d'éclat (vide = toujours vif).
	/// \param requiresMechanism 09/12/2026 — identifiant d'un objet à deux états : le vortex
	///        reste invisible tant que cet objet est fermé (même condition que le passage qu'il
	///        marque, PassageSpec::requiresMechanism). Vide = toujours visible.
	/// Effet de bord : w.vortices.
	void PlaceVortex(World& w, Vec2 p, double groundY, Vec2 facing, VortexDef::Kind kind,
		std::vector<std::string> quests, double radiusM = 2.5, std::string requiresMechanism = {});

	/// Paramètres d'un passage à conditions (déclencheur du shard).
	struct PassageSpec
	{
		std::string id;              ///< identifiant stable, unique dans le monde
		std::string name;            ///< nom lisible (journaux du shard)
		Vec2   from;                 ///< centre du déclencheur (GLOBAL, m)
		double fromY = 0.0;          ///< altitude du déclencheur (m)
		double radiusM = 2.5;        ///< rayon du déclencheur (m)
		Vec2   to;                   ///< point d'arrivée (GLOBAL, m)
		double toY = 0.0;            ///< altitude du sol à l'arrivée (m)
		Vec2   toFacing{ 0.0, 1.0 }; ///< direction regardée à l'arrivée
		std::vector<std::string> requiredQuests; ///< quêtes exigées (acceptée, prête ou terminée)
		std::string deniedMessage;   ///< message affiché en cas de refus
		std::string toInstance;      ///< modèle de carte instanciée (vide = même carte)
		bool instanceExit = false;   ///< sortie d'une carte instanciée (retour devant la porte d'entrée)
		std::string requiresMechanism; ///< mécanisme qui doit être ouvert pour passer (vide = aucun)
		/// Conditions lunaires (12/12/2026) : phases du cycle des portes (0..7) pendant lesquelles
		/// le passage s'ouvre ; vide = à toute phase. À reporter sur le vortex qui le marque
		/// (VortexDef::lunarPhases).
		std::vector<int> lunarPhases;
	};

	/// Pose un passage à conditions. L'arrivée est relevée de 5 cm (pas d'encastrement).
	/// Règle du propriétaire (05/12/2026) : jamais de condition sur la taille du groupe.
	/// Effet de bord : w.passages.
	void PlacePassage(World& w, const PassageSpec& spec);

	/// Pose un bloqueur invisible entre deux points : mur de \p heightM à partir de \p baseY.
	/// Sans effet si les deux points sont confondus. Effet de bord : w.blockers.
	void PlaceBlockerSegment(World& w, const std::string& id, Vec2 a, Vec2 b, double baseY, double heightM,
		double thicknessM = 0.3);

	/// Pose un bloqueur invisible rectangulaire : axe long \p along (normalisé ici),
	/// demi-dimensions \p halfAlongM × \p halfThickM. Effet de bord : w.blockers.
	void PlaceBlockerBox(World& w, const std::string& id, Vec2 center, Vec2 along, double halfAlongM,
		double halfThickM, double baseY, double heightM);

	/// Pose un SIÈGE (interactible sans mesh) : le joueur qui appuie sur la touche
	/// d'interaction à moins de \p radiusM s'assoit en \p p, tourné vers \p facing.
	/// \param yOffsetM décalage vertical du personnage assis par rapport à sa hauteur debout (m)
	/// Effet de bord : w.interactables (zone.json, client seul).
	/// \param lie vrai : couchage (le joueur s'allonge, tête à l'opposé de \p facing)
	/// \param seatHeightM hauteur du dessus de l'assise au-dessus du sol (m, FIX.22) ; 0 = inconnue
	///        (rebord, souche : ancien placement, pieds au sol décalés de \p yOffsetM)
	void PlaceSeat(World& w, Vec2 p, Vec2 facing, double yOffsetM = 0.0, double radiusM = 1.2, bool lie = false,
		double seatHeightM = 0.0);

	/// Ajoute un siège pour chaque place de chaque meuble d'assise ou de couchage du catalogue
	/// présent dans w.scatter (chaise, banc, tabouret… : interaction Seat ; lits : interaction
	/// Bed), posé par n'importe quel lieu. Un meuble couché (inclinaison non nulle) est ignoré. À appeler UNE fois,
	/// quand le décor de la cellule est complet (fait par l'écriture de la cellule).
	/// \return nombre de sièges ajoutés. Effet de bord : w.interactables.
	size_t AppendSeatsFromScatter(World& w);

	// ---------------------------------------------------------------------------------
	// 1 bis. Objets à deux états (07/12/2026) — docs/world/BOITE_A_OUTILS.md §8
	// ---------------------------------------------------------------------------------
	// Chaque outil pose DEUX choses de même identifiant : le mécanisme du shard (w.mechanisms,
	// qui tient l'état) et l'interactible du client (w.interactables : partie fixe, partie
	// mobile affichée fermée ou ouverte). L'identifiant doit être unique dans le monde.

	/// Réglages communs d'un objet à deux états.
	struct MechanismSpec
	{
		std::string id;       ///< identifiant stable, unique dans le monde
		std::string name;     ///< nom affiché au joueur (invite) et dans les journaux
		Vec2   p;             ///< position au sol (GLOBAL, m)
		double groundY = 0.0; ///< altitude du sol (m)
		double yawDeg = 0.0;  ///< lacet du mesh (degrés ; YawFacing / YawAlong)
		std::string event;    ///< événement signalé à la carte instanciée à l'ouverture (vide = aucun)
		std::string notice;   ///< message aux joueurs présents à l'ouverture (vide = aucun)
		uint32_t resetSeconds = 0; ///< monde persistant : refermé après ce délai (s), 0 = jamais
	};

	/// Levier au sol : le joueur l'actionne, il ouvre les mécanismes \p opens (herse, trappe).
	/// Effet de bord : w.mechanisms, w.interactables.
	void PlaceLever(World& w, const MechanismSpec& spec, std::vector<std::string> opens = {});

	/// Herse en travers d'un passage : fermée, elle bloque (mur de \p widthM, client) ; ouverte,
	/// elle se lève. Sans levier ni suite, le joueur l'ouvre lui-même. \p spec.yawDeg aligne
	/// l'axe X du mesh sur la largeur du passage (YawAlong de la direction du mur).
	/// \param widthM   largeur du passage à fermer (m) ; l'échelle de la herse s'y ajuste
	/// \param sequence leviers à actionner DANS L'ORDRE pour l'ouvrir (énigme) ; vide = aucun
	/// Effet de bord : w.mechanisms, w.interactables.
	void PlaceGate(World& w, const MechanismSpec& spec, double widthM, std::vector<std::string> sequence = {});

	/// Trappe au sol. Ouverte, elle rend franchissable le passage qui l'exige
	/// (PassageSpec::requiresMechanism : descente vers l'étage ou la salle du dessous).
	/// Sans levier, le joueur l'ouvre lui-même. Effet de bord : w.mechanisms, w.interactables.
	void PlaceTrapdoor(World& w, const MechanismSpec& spec);

	/// Partage du butin d'un coffre dans une carte instanciée (décision du propriétaire du
	/// 08/12/2026). Joué seul, ou dans le monde persistant : le butin va toujours au joueur.
	enum class LootShare : uint8_t
	{
		Personal = 0, ///< PETIT coffre (échelle 0,7) : à chaque joueur vivant présent son propre butin
		Roll = 1,     ///< GROS coffre (échelle 1) : chaque objet est tiré entre les joueurs — besoin / envie / passe
	};
	/// Échelle du modèle Chest_Locked_1 selon le partage : le joueur distingue les deux à l'œil.
	double LootChestScale(LootShare share);

	/// Coffre à butin : s'ouvre une fois ; le shard donne le butin de la source \p lootSource
	/// de loot/loot_tables.txt, selon \p share (petit coffre par défaut).
	/// Effet de bord : w.mechanisms, w.interactables.
	void PlaceLootChest(World& w, const MechanismSpec& spec, uint32_t lootSource, LootShare share = LootShare::Personal);

	/// Marque non actionnables par le joueur les herses et trappes qu'un levier de la cellule
	/// commande (l'invite d'interaction ne leur est alors pas proposée). À appeler UNE fois,
	/// quand les mécanismes de la cellule sont tous posés (fait par l'écriture de la cellule).
	/// Effet de bord : w.interactables.
	void FinalizeMechanisms(World& w);

	/// Zone de déclenchement invisible : « ouverte » une fois, quand un joueur vivant entre dans
	/// \p radiusM. Sert à signaler un événement (\p spec.event : objectif, départ de minuterie)
	/// ou à afficher un message. Aucun interactible. Effet de bord : w.mechanisms.
	void PlaceTriggerZone(World& w, const MechanismSpec& spec, double radiusM);

	// --- Quêtes (lot 3 du 08/12/2026, docs/world/QUETES.md) ---

	/// Point de quête : disque de \p radiusM mètres visé par les objectifs « explorer »,
	/// « survivre » et « défendre » sous la cible `spot:<id>`. Rien de visible : marquer le lieu
	/// par un décor. \param id unique dans la carte. Effet de bord : w.questSpots.
	void PlaceQuestSpot(World& w, const std::string& id, const std::string& name, Vec2 p, double groundY, double radiusM);

	/// Objet de quête : objet du décor que le joueur examine ou actionne (touche E), visé par les
	/// objectifs « interagir », « enquêter » et « sauver » sous la cible `object:<id>`. Sans état :
	/// chaque joueur peut l'utiliser. \param mesh chemin relatif au contenu (vide = aucun mesh :
	/// l'objet est un décor déjà posé). \param label nom de l'invite. \param message texte affiché
	/// au joueur quand il l'utilise. \param reachM portée d'interaction (m).
	/// Effet de bord : w.questSpots, w.interactables.
	void PlaceQuestObject(World& w, const std::string& id, const std::string& label, const std::string& message,
		Vec2 p, double groundY, double yawDeg = 0.0, const std::string& mesh = "", double reachM = 2.5);

	/// Repère de quête (lot 4 du 10/12/2026) : indique au client où mener le joueur pour une
	/// étape dont la cible n'est ni un PNJ, ni un point, ni un objet, ni une escorte — par
	/// exemple la mission d'une opération, « operation:<opération>:<mission> ». \param target
	/// cible exacte de l'étape (quests/quest_definitions.json). Le fichier est livré au client :
	/// ne jamais y désigner un lieu secret. Effet de bord : w.questPoiExtras.
	void PlaceQuestPoi(World& w, const std::string& target, Vec2 p);

	// --- Escortes et infiltrations (lot 3 bis du 09/12/2026, docs/world/QUETES.md §13) ---

	/// Escorte : un PNJ qui suit le trajet \p path (points GLOBAUX, au moins 2 ; l'altitude de
	/// chaque point est celle du terrain) et que l'objectif « escorter » vise sous
	/// `escort:<id>`. Le PNJ n'existe que pendant une escorte : rien n'est posé dans le monde.
	/// \param archetypeId PNJ escorté (non attaquable par les joueurs ; ses points de vie sont
	///        ceux de l'archétype). \param wagonArchetypeId chariot qui le suit, 0 = aucun.
	/// \param ambushes créatures qui surgissent à un point du trajet (atPoint ≥ 1).
	/// Une escorte à moins de 2 points ou sans archétype est refusée (avertissement).
	/// Effet de bord : w.questEscorts.
	void PlaceEscortRoute(World& w, const std::string& id, const std::string& name, uint32_t archetypeId,
		const std::vector<Vec2>& path, std::vector<QuestAmbushGen> ambushes = {}, double speedMps = 1.8,
		uint32_t wagonArchetypeId = 0);

	/// Garde d'infiltration de la zone gardée \p zone (`alertZone` des étapes « s'infiltrer »).
	/// \param path un point : garde posté tourné vers \p yawDeg (0 = +Z, 90 = +X) ; plusieurs :
	///        ronde en aller-retour. \param visionDeg ouverture totale du cône de vision.
	/// \param rangeM portée de vue sur un joueur debout (moitié s'il est accroupi).
	/// Les gardes n'existent que tant qu'un joueur s'infiltre dans la zone : rien n'est posé
	/// dans le monde. Règle d'usage : le shard ne connaît pas les murs, un garde voit donc à
	/// travers ; garder des portées courtes et ne pas adosser un garde à une cloison que le
	/// joueur longe. Effet de bord : w.questGuards.
	void PlaceGuard(World& w, const std::string& id, const std::string& zone, uint32_t archetypeId,
		const std::vector<Vec2>& path, double yawDeg = 0.0, double visionDeg = 120.0, double rangeM = 14.0,
		double speedMps = 1.4);

	// ---------------------------------------------------------------------------------
	// 2. Outils composés
	// ---------------------------------------------------------------------------------

	/// Entrée d'une quête ou d'un raid : un déclencheur devant la porte, son vortex, et
	/// l'endroit où le joueur arrive.
	struct EntranceSpec
	{
		std::string id;                 ///< identifiant stable du passage
		std::string name;               ///< nom lisible (journaux du shard)
		Vec2   door;                    ///< centre du déclencheur et du vortex (GLOBAL, m)
		double doorY = 0.0;             ///< altitude du sol devant la porte (m)
		Vec2   outward{ 0.0, 1.0 };     ///< direction vers l'extérieur (le vortex regarde par là)
		double radiusM = 2.5;           ///< rayon du déclencheur et du vortex (m)
		std::vector<std::string> requiredQuests; ///< quêtes exigées (vide = libre)
		std::string deniedMessage;      ///< message en cas de refus
		/// Carte instanciée (world/instances/instance_templates.json) ; non vide : le groupe
		/// rejoint son exemplaire et \p arrival sert de point de RETOUR devant la porte.
		std::string toInstance;
		Vec2   arrival;                 ///< arrivée (même carte) ou retour devant la porte (instance)
		double arrivalY = 0.0;          ///< altitude du sol à l'arrivée (m)
		Vec2   arrivalFacing{ 0.0, 1.0 }; ///< direction regardée à l'arrivée
	};

	/// Entrée de QUÊTE (vortex bleu). Effet de bord : w.passages, w.vortices.
	void PlaceQuestEntrance(World& w, const EntranceSpec& spec);
	/// Entrée de RAID (vortex violet). Effet de bord : w.passages, w.vortices.
	void PlaceRaidEntrance(World& w, const EntranceSpec& spec);

	/// Sortie d'une carte instanciée : déclencheur + vortex toujours vif, de la couleur du
	/// contenu quitté ; le shard renvoie le joueur devant la porte par laquelle il est entré.
	/// \param facing direction que regarde le vortex (vers l'intérieur de la salle)
	/// Effet de bord : w.passages, w.vortices.
	void PlaceInstanceExit(World& w, const std::string& id, const std::string& name, Vec2 p, double groundY,
		Vec2 facing, VortexDef::Kind kind, double radiusM = 2.2);

	/// Arrivée d'un modèle de carte instanciée (là où le groupe apparaît dans son exemplaire).
	/// Effet de bord : w.instanceEntries.
	void PlaceInstanceArrival(World& w, const std::string& templateId, Vec2 p, double y, Vec2 facing);

	/// Volée d'escalier droite entre deux altitudes, faite de modules Stairs_Exterior_Straight
	/// (marches marchables du catalogue de pièces).
	struct StairSpec
	{
		Vec2   foot;                  ///< pied de l'escalier : bord avant de la première marche (GLOBAL, m)
		double footY = 0.0;           ///< altitude du sol au pied (m)
		double topY = 0.0;            ///< altitude du palier d'arrivée (m), > footY
		Vec2   ascent{ 0.0, 1.0 };    ///< direction horizontale de la montée (normalisée ici)
		double widthM = 2.0;          ///< largeur voulue (m) ; arrondie à un nombre entier de modules
		double moduleScale = 1.0;     ///< échelle visée des modules (1 = contremarche ≈ 20 cm)
		bool   sideBlockers = false;  ///< garde-corps invisibles des deux côtés
		double railHeightM = 1.1;     ///< hauteur des garde-corps au-dessus des marches (m)
		std::string id;               ///< préfixe des identifiants de bloqueurs
	};

	/// Résultat de PlaceStairFlight.
	struct StairFlight
	{
		bool   ok = false;        ///< faux : dénivelé nul, négatif ou trop faible pour un module
		int    modules = 0;       ///< modules dans le sens de la montée
		int    columns = 0;       ///< modules côte à côte
		double scale = 1.0;       ///< échelle appliquée (ajustée pour tomber juste sur topY)
		double riserM = 0.0;      ///< hauteur d'une contremarche (m)
		double runM = 0.0;        ///< longueur horizontale totale (m)
		double widthM = 0.0;      ///< largeur réelle (m)
		Vec2   top;               ///< bord du palier d'arrivée (GLOBAL, m)
	};

	/// Calcule une volée (sans rien poser) : mêmes règles que PlaceStairFlight.
	StairFlight PlanStairFlight(const StairSpec& spec);

	/// Pose la volée : l'échelle des modules est ajustée (±17 % au plus autour de
	/// \p moduleScale à partir de trois modules ; contremarche de 12 à 26 cm dans tous les
	/// cas à l'échelle 1) pour que la dernière marche arrive EXACTEMENT à topY.
	/// Effet de bord : w.scatter (modules solides, pièces de bâtiment), w.blockers si demandé.
	StairFlight PlaceStairFlight(World& w, const StairSpec& spec);

	// ---------------------------------------------------------------------------------
	// 3. Catalogue
	// ---------------------------------------------------------------------------------

	/// Interaction d'un outil. Seat : actif (le joueur s'assoit, cf. AppendSeatsFromScatter).
	/// Bed (10/12/2026) : actif (le joueur s'allonge). Container : prévu, sans effet en jeu.
	/// Lever et Hatch (07/12/2026) : objets à deux états (docs/world/BOITE_A_OUTILS.md,
	/// « Objets à deux états »), prévus. Valeurs ajoutées en fin : l'ordre existant ne change pas.
	enum class Interaction : uint8_t { None = 0, Seat, Bed, Container, Lever, Hatch };

	/// Un outil du catalogue : un décor nommé et ses réglages par défaut.
	struct ToolDef
	{
		const char* id;           ///< identifiant stable (français, minuscules, sans accent)
		const char* family;       ///< mobilier | eau | lumiere | roche | cristal | donjon | escalier | cloture
		const char* mesh;         ///< mesh de meshes/props/ (sans extension)
		uint8_t flags;            ///< kSolid | kPiece | kOccluder
		uint8_t cull;             ///< kCullFar / kCullMedium / kCullNear
		double collisionR;        ///< rayon de collision (m), 0 = empreinte automatique
		Interaction interaction;  ///< interaction (Seat et Bed actifs ; Container prévu)
		/// Lumière attachée : portée (m), 0 = aucune. Posée à 90 % de la hauteur du mesh,
		/// flamme orangée, allumée la nuit seulement.
		double lightRadiusM;
		const char* usage;        ///< règle d'usage en une phrase
	};

	/// Places d'un outil d'interaction Seat ou Bed (échelle 1, repère local du mesh).
	/// Seat : \p count places alignées sur l'axe X, espacées de \p spacingM ; le joueur regarde
	/// vers +Z (le dossier des chaises du kit est en -Z). Bed : le joueur s'allonge sur le dos,
	/// la tête à l'opposé de la direction donnée (qui va donc de l'oreiller au pied du lit).
	/// Outil sans place : count = 0.
	struct SeatLayout
	{
		int count = 0;            ///< nombre de places
		double spacingM = 0.0;    ///< écart entre deux places, en travers de la direction regardée
		bool lie = false;         ///< vrai : couchage (emote « Lie »)
		bool alongX = false;      ///< vrai : la direction regardée est +X local (lit en long sur X) ; faux : +Z
		double forwardM = 0.0;    ///< décalage du personnage le long de la direction regardée (m)
		double yOffsetM = 0.0;    ///< lit : hauteur du matelas au-dessus du sol (m) ; siège : 0
		double seatHeightM = 0.0; ///< siège : dessus de l'assise au-dessus du sol (m, mesuré sur le mesh, FIX.22)
	};
	SeatLayout SeatLayoutOf(const ToolDef& tool);

	/// Tous les outils du catalogue (ordre stable).
	std::span<const ToolDef> Catalog();
	/// Outil d'identifiant \p id, ou nullptr.
	const ToolDef* FindTool(std::string_view id);

	/// Pose un outil du catalogue au sol, avec ses réglages par défaut (et sa lumière).
	/// \param lightId identifiant de la lumière attachée (ignoré si l'outil n'en a pas)
	/// \return indice dans w.scatter, ou SIZE_MAX si \p id est inconnu (rien n'est posé).
	/// Effet de bord : w.scatter, w.pointLights.
	size_t Place(World& w, std::string_view id, Vec2 p, double yawDeg, double scale = 1.0,
		const std::string& lightId = std::string());

	/// Comme Place, mais sur un PLANCHER d'altitude absolue \p floorY (m) au lieu du terrain :
	/// étage, socle de ville-tour, salle bâtie au-dessus du sol. La lumière attachée suit.
	/// \return indice dans w.scatter, ou SIZE_MAX si \p id est inconnu (rien n'est posé).
	/// Effet de bord : w.scatter, w.pointLights.
	size_t PlaceOnFloor(World& w, std::string_view id, Vec2 p, double floorY, double yawDeg, double scale = 1.0,
		const std::string& lightId = std::string());

	/// Pose un outil SUSPENDU (stalactite, chaîne, cage, poulie…) : le SOMMET du mesh touche la
	/// voûte d'altitude absolue \p ceilingY (m). La lumière attachée suit.
	/// \return indice dans w.scatter, ou SIZE_MAX si \p id est inconnu (rien n'est posé).
	/// Effet de bord : w.scatter, w.pointLights.
	size_t PlaceHanging(World& w, std::string_view id, Vec2 p, double ceilingY, double yawDeg, double scale = 1.0,
		const std::string& lightId = std::string());

	/// Pose un outil MURAL (anneau, torchère, bannière, tapisserie…) : son dos est plaqué contre
	/// le mur qui passe par \p wallPoint, sa face regarde vers \p outward (du mur vers la salle),
	/// son point bas est à l'altitude absolue \p baseY (m). La lumière attachée suit.
	/// \return indice dans w.scatter, ou SIZE_MAX si \p id est inconnu (rien n'est posé).
	/// Effet de bord : w.scatter, w.pointLights.
	size_t PlaceOnWall(World& w, std::string_view id, Vec2 wallPoint, Vec2 outward, double baseY, double scale = 1.0,
		const std::string& lightId = std::string());

	// ---------------------------------------------------------------------------------
	// 4. Kits d'ambiance (10/12/2026) — docs/world/BOITE_A_OUTILS.md §9
	// ---------------------------------------------------------------------------------
	// Un kit est un PLAN : une liste d'outils du catalogue, placés dans le repère d'une pièce
	// (u : distance au mur du fond, v : écart latéral). Le plan est calculé sans rien poser
	// (fonction pure, testable), puis PlaceKit le pose dans le repère voulu. Un kit n'ajoute
	// que du décor : ni murs, ni lumière, ni mécanisme. Il se pose en plus de l'existant.

	/// Façon de poser un objet de kit. Valeurs ajoutées en fin : l'ordre existant ne change pas.
	enum class KitMount : uint8_t
	{
		Floor = 0, ///< posé au sol (ou sur le plancher du repère)
		Wall,      ///< plaqué au mur qui passe par (u, v), face tournée vers faceDeg ; bas à heightM du sol
		Ceiling,   ///< suspendu à une voûte située à heightM au-dessus du sol
	};

	/// Un objet d'un kit, dans le repère de la pièce.
	struct KitItem
	{
		const char* tool = "";  ///< identifiant du catalogue
		double u = 0.0;         ///< distance au mur du fond (m)
		double v = 0.0;         ///< écart latéral (m), positif du côté de KitFrame::right
		double faceDeg = 0.0;   ///< direction regardée par l'avant de l'objet : 0 = vers la salle, 90 = vers right
		double scale = 1.0;     ///< échelle uniforme
		KitMount mount = KitMount::Floor; ///< sol, mur ou voûte
		double heightM = 0.0;   ///< mur : hauteur du bas de l'objet ; voûte : hauteur de la voûte (m au-dessus du sol)
	};

	/// Repère d'une pièce : où et dans quel sens poser un kit.
	struct KitFrame
	{
		Vec2 origin;                 ///< milieu du mur du fond, au sol (GLOBAL, m)
		Vec2 into{ 0.0, 1.0 };       ///< direction du mur du fond vers la salle (normalisée par PlaceKit)
		Vec2 right{ 1.0, 0.0 };      ///< direction latérale des v positifs (normalisée par PlaceKit)
		bool onFloor = false;        ///< vrai : poser sur le plancher d'altitude floorY ; faux : sur le terrain
		double floorY = 0.0;         ///< altitude absolue du plancher (m), lue si onFloor
	};

	/// Occupation d'une cellule de geôle (kit « geôle »).
	enum class CellMood : uint8_t
	{
		Occupied = 0, ///< bat-flanc, paille, seau
		Shackled,     ///< + dé de pierre à fers et boulet
		Forgotten,    ///< + squelette couché sur la paille
		Chained,      ///< + pilier au squelette enchaîné, face à la grille
	};

	/// Plan d'une CELLULE de geôle de \p widthM × \p depthM (m, intérieur ; 3,6 m au moins
	/// dans chaque sens, sinon plan vide). Le mur du fond est à u = 0, la grille à u = depthM.
	/// La bande du fond (u < 1,3 m) reste libre : banc, anneaux ou porte y tiennent.
	std::vector<KitItem> GeoleCellKit(double widthM, double depthM, CellMood mood);

	/// Plan d'un POSTE DE QUESTION adossé à un mur : vierge de fer, table et brasero contre le
	/// mur, chevalet devant. Emprise à garder libre : 7 m le long du mur × 4 m devant lui.
	std::vector<KitItem> QuestionPostKit();

	/// Plan d'une CRYPTE adossée à un mur : sarcophage le long du mur, cercueil, tas de
	/// crânes, cierges et crâne-bougeoir. Emprise à garder libre : 6 m le long du mur × 3,5 m.
	std::vector<KitItem> CryptKit();

	/// Plan d'un LABORATOIRE de \p widthM × \p depthM (m ; 12 × 10 m au moins, sinon plan
	/// vide) : athanor et soufflet dans un coin du fond, cuve à spécimen, creuset, mortier,
	/// séchoir à herbes et table d'alchimie le long des murs, lutrin et caisse de réactifs.
	/// Le CENTRE de la pièce (4 × 5 m) reste libre : une table existante peut y rester.
	std::vector<KitItem> LaboratoryKit(double widthM, double depthM);

	/// Plan d'un CHŒUR DE TEMPLE : idole (ou place laissée à un autel existant si \p withIdol
	/// est faux) en (1, 0), coupes d'offrandes, braseros froids, bannières, encensoirs, cercle
	/// rituel et cierges devant. Emprise à garder libre : 9 m de large × 8 m de profondeur.
	std::vector<KitItem> TempleKit(bool withIdol);

	/// Plan d'un COIN DE GROTTE adossé à une paroi (emprise : 8 m le long de la paroi × 4 m),
	/// en trois variantes (0 : champignons et rocher ; 1 : colonne brisée et vasque ; 2 :
	/// stalagmites et nid). \p ceilingM > 0 : ajoute les objets suspendus (stalactites,
	/// racines) à cette hauteur de voûte ; 0 : aucun objet suspendu.
	std::vector<KitItem> CaveKit(int variant, double ceilingM);

	/// Plan d'un QUARTIER DE CASERNE (emprise : 10 m de large × 7 m) : râtelier, boucliers,
	/// faisceaux de lances et étendards au fond, table de guerre, cibles et baril de flèches.
	/// \p withBeds : ajoute quatre paillasses (dortoir) ; faux pour un camp sous tentes.
	std::vector<KitItem> BarracksKit(bool withBeds);

	/// Pose un plan dans le repère \p frame. Un identifiant inconnu est ignoré (avertissement).
	/// \param idPrefix préfixe des identifiants de lumière des objets qui en portent une
	/// \return nombre d'objets posés. Effet de bord : w.scatter, w.pointLights.
	size_t PlaceKit(World& w, const KitFrame& frame, std::span<const KitItem> items, const std::string& idPrefix = std::string());
}
