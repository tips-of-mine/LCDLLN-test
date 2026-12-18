# Boîte à outils de construction de carte

Bibliothèque commune d'objets et de fonctions de pose du générateur de monde
(`tools/world_gen`). Elle sert à construire ou ajuster un lieu (ville, camp, donjon,
salle instanciée) sans réécrire à chaque fois les mêmes aides.

- Code : `tools/world_gen/lib/Toolbox.h` (API documentée) et `Toolbox.cpp` (catalogue).
- Tests : `TestBoiteAOutils` dans `tools/world_gen/tests/WorldGenTests.cpp`.
- Origine : demande du propriétaire du 06/12/2026 (lot A « socle »).

## 1. Principe

Un lieu est écrit en C++ dans le générateur (`Oracle.cpp`, `Settlements.cpp`,
`Landmarks.cpp`…). Il remplit le `World` de sa cellule ; `Output.cpp` écrit ensuite les
fichiers lus par le client et le shard. La boîte à outils est la seule porte d'entrée
recommandée pour remplir ce `World` :

| Étage | Fonctions | Écrit dans | Lu par |
|---|---|---|---|
| Primitives | `PlaceProp` | `w.scatter` → `scatter.bin` | client |
| | `PlaceSeat` | `w.interactables` → `zone.json` `world.interactables` | client |
| | `PlaceLight` | `w.pointLights` → `zone.json` `world.point_lights` | client |
| | `PlaceVortex` | `w.vortices` → `zone.json` `world.vortices` | client |
| | `PlacePassage` | `w.passages` → `passages.json` | shard |
| | `PlaceBlockerSegment`, `PlaceBlockerBox` | `w.blockers` → `zone.json` `world.blockers` (client) et `blockers.json` (shard, §5) | client et shard |
| | `PlaceLever`, `PlaceGate`, `PlaceTrapdoor`, `PlaceLootChest`, `PlaceTriggerZone` (§8) | `w.mechanisms` → `mechanisms.json` ; `w.interactables` → `zone.json` | shard et client |
| | `PlaceEscortRoute`, `PlaceGuard` ([`QUETES.md`](QUETES.md) §13) | `w.questEscorts`, `w.questGuards` → `quest_routes.json` (shard seul) ; départ de l'escorte dans `quest_poi.json` |
| | `PlaceQuestSpot`, `PlaceQuestObject` ([`QUETES.md`](QUETES.md) §5) | `w.questSpots` → `quest_spots.json` ; `w.interactables` → `zone.json` (clé `quest_object`) | shard et client |
| | `PlaceQuestPoi` ([`OPERATIONS.md`](OPERATIONS.md) §5) | `w.questPoiExtras` → `quest_poi.json` : repère du suivi pour une étape dont la cible n'est ni un PNJ, ni un point, ni un objet, ni une escorte (mission d'opération) | client |
| Outils composés | `PlaceQuestEntrance`, `PlaceRaidEntrance`, `PlaceInstanceExit`, `PlaceInstanceArrival` | passages + vortex + arrivées | client et shard |
| | `PlaceStairFlight` (`PlanStairFlight` pour calculer sans poser) | modules d'escalier + garde-corps | client |
| Catalogue | `Place(w, "identifiant", …)` | décor + lumière attachée | client |
| | `PlaceOnFloor(w, "identifiant", p, floorY, …)` | même chose, sur un plancher d'altitude absolue | client |
| | `PlaceHanging(w, "identifiant", p, ceilingY, lacet)` | objet suspendu : son sommet touche la voûte d'altitude absolue `ceilingY` | client |
| | `PlaceOnWall(w, "identifiant", pointDuMur, versLaSalle, baseY)` | objet mural : dos plaqué au mur, bas à l'altitude absolue `baseY` | client |
| Kits d'ambiance (§9) | `GeoleCellKit`, `QuestionPostKit`, `CryptKit`, `LaboratoryKit`, `TempleKit`, `CaveKit`, `BarracksKit` (plans), `PlaceKit` (pose) | décors du catalogue, dans le repère d'une pièce | client |

Tout est en coordonnées GLOBALES (mètres). Les altitudes des décors sont relatives au
sol (`yOffset`) ; celles des lumières, passages, vortex et bloqueurs sont absolues.

## 2. Mode d'emploi

```cpp
#include "Toolbox.h"
namespace tb = tools::world_gen::toolbox;

// Un objet du catalogue, posé au sol, tourné vers la place.
tb::Place(w, "fontaine", centre, tb::YawFacing(versLaPlace));

// Un brasero avec sa lumière (allumée la nuit) : donner un identifiant de lumière unique.
tb::Place(w, "brasero_colonne", seuil, 0.0, 1.0, c.id + "_brasero_seuil");

// Une entrée de raid : déclencheur, vortex violet et retour devant la porte.
tb::EntranceSpec e;
e.id = c.id + "_porte_crypte";  e.name = "Porte de la crypte";
e.door = porte;  e.doorY = solPorte;  e.outward = versLExterieur;
e.requiredQuests = { "crypte_appel" };
e.deniedMessage = "La porte reste close.";
e.toInstance = "crypte";               // modèle de world/instances/instance_templates.json
e.arrival = devantLaPorte;  e.arrivalY = solPorte;  e.arrivalFacing = versLExterieur;
tb::PlaceRaidEntrance(w, e);

// Dans la carte instanciée : l'arrivée du groupe et la sortie.
tb::PlaceInstanceArrival(w, "crypte", arrivee, sol, versLaSalle);
tb::PlaceInstanceExit(w, c.id + "_crypte_sortie", "Sortie de la crypte", sortie, sol, versLaSalle,
    VortexDef::Kind::Raid);

// Un escalier de 4 m de large entre deux étages, avec garde-corps invisibles.
tb::StairSpec st;
st.foot = pied;  st.footY = 12.0;  st.topY = 18.5;  st.ascent = versLeHaut;
st.widthM = 4.0;  st.sideBlockers = true;  st.id = c.id + "_escalier_nord";
const tb::StairFlight vol = tb::PlaceStairFlight(w, st);   // vol.top = bord du palier

// Un mur invisible derrière une rambarde (1,1 m : franchissable en sautant).
tb::PlaceBlockerSegment(w, c.id + "_rambarde_quai", a, b, solQuai, 1.1);

// Une herse de 8 m que lève un levier, et un coffre derrière elle (§8).
tb::MechanismSpec herse;
herse.id = c.id + "_herse";  herse.name = "Herse de la crypte";
herse.p = seuil;  herse.groundY = sol;  herse.yawDeg = tb::YawAlong(directionDuMur);
tb::PlaceGate(w, herse, 8.0);
tb::MechanismSpec levier;
levier.id = c.id + "_levier";  levier.name = "Levier de la crypte";
levier.p = presDuMur;  levier.groundY = sol;
tb::PlaceLever(w, levier, { herse.id });
tb::MechanismSpec coffre;
coffre.id = c.id + "_coffre";  coffre.name = "Coffre de la crypte";
coffre.p = fondDeSalle;  coffre.groundY = sol;  coffre.event = "crypte:secret";
tb::PlaceLootChest(w, coffre, 9010);   // source de loot/loot_tables.txt
```

Exemples complets : le donjon de la salle des Échos (`tools/world_gen/lib/OracleEchoHall.cpp`,
[`SALLE_DES_ECHOS.md`](SALLE_DES_ECHOS.md)) et le Champ des épreuves du camp de l'Oracle, terrain de quêtes en
monde ouvert (`tools/world_gen/lib/OracleTrials.cpp`, [`QUETES.md`](QUETES.md) §7).

## 3. Règles d'usage

1. **Portails** : toute entrée de quête ou de raid passe par `PlaceQuestEntrance` /
   `PlaceRaidEntrance` (vortex bleu ou violet posé sur le déclencheur). Toute carte
   instanciée a une sortie posée par `PlaceInstanceExit`. L'accès dépend des quêtes,
   jamais du nombre de joueurs (règle du 05/12/2026).
2. **Murs invisibles** : un bloqueur double toujours un obstacle visible (rambarde,
   grille, éboulis, végétation dense). Jamais de mur invisible en terrain ouvert. Hauteur
   1,1 m pour un garde-corps franchissable en sautant, 3 m ou plus pour un vrai mur.
   Les bloqueurs sont vérifiés par le client seul ; la vérification par le shard est
   prévue au lot « interactions ».
3. **Escaliers** : ne pas aligner les modules à la main. `PlaceStairFlight` ajuste
   l'échelle pour que la dernière marche arrive exactement au palier ; la contremarche
   reste entre 12 et 26 cm (praticable du nain au démon ailé). Le relief sous la volée
   n'a pas besoin de suivre la pente : les marches portent le joueur.
4. **Lumières** : au plus 64 lumières proches sont rendues ; baliser, ne pas tapisser.
   Un identifiant de lumière est unique dans la cellule.
5. **Identifiants** : stables, préfixés par l'identifiant du lieu (`c.id + "_…"`).
6. **Secrets** : un lieu secret reste absent de la carte et des fichiers livrés au
   client ; la boîte à outils ne change rien à cette règle.
7. **Interaction** : la colonne « Interaction » du catalogue indique le comportement de
   l'objet. « siège » est actif (§7) ; « lit » et « coffre » sont prévus et restent pour
   l'instant des décors.

## 4. Catalogue

Un outil = un décor de `game/data/meshes/props/` avec ses réglages par défaut.
« Collision : oui (pièce) » = boîtes fines de `game/data/collision/building_pieces.json`.

### Mobilier

| Identifiant | Mesh | Collision | Lumière | Interaction | Règle d'usage |
|---|---|---|---|---|---|
| `chaise` | `Chair_1` | oui | — | siège | Assise simple : auberges, maisons, salles communes. |
| `chaise_gothique` | `Chair_Gothic_1` | oui | — | siège | Assise haute : temples, salles de conseil, palais. |
| `fauteuil` | `Armchair_Carved_1` | oui | — | siège | Assise de notable : bureaux, bibliotheques. |
| `tabouret` | `Stool` | oui | — | siège | Assise basse : ateliers, comptoirs, postes de garde. |
| `banc` | `Bench` | oui | — | siège | Assise a plusieurs : places, tables longues, salles d'attente. |
| `trone_bois` | `Throne_Wood_1` | oui | — | siège | Siege de chef : un seul par lieu, face a l'entree. |
| `table` | `Table_Large` | oui | — | — | Table commune ; poser les assises a 0,9 m de son bord. |
| `table_nappe` | `Table_Large_Cloth` | oui | — | — | Table dressee : auberges, banquets. |
| `table_longue` | `Table_Carved_Long_1` | oui | — | — | Table de banquet ou de conseil. |
| `table_pierre` | `Table_Stone_1` | oui | — | — | Table d'exterieur, d'autel ou de donjon. |
| `lit` | `Bed_Twin1` | oui | — | lit (2 places) | Lit simple : chambres d'auberge, maisons. |
| `lit_paillasse` | `Bed_Pallet_1` | oui | — | lit (1 place) | Couchage pauvre : casernes, geoles, camps. |
| `lit_baldaquin` | `Bed_Canopy_1` | oui | — | lit (2 places) | Lit de notable : palais, chambres de maitre. |
| `armoire` | `Wardrobe_Painted_1` | oui | — | — | Rangement haut, dos au mur. |
| `bibliotheque` | `Bookcase_Tall_1` | oui | — | — | Rayonnage de livres, dos au mur. |
| `coffre` | `Chest_Wood` | oui | — | coffre | Coffre : recompense de curiosite, jamais en plein passage. |
| `tonneau` | `Barrel` | oui | — | — | Remplissage de caves, quais, arriere-cours. |
| `caisse` | `Crate_Wooden` | oui | — | — | Remplissage d'entrepots et de quais ; empilable. |

### Eau

| Identifiant | Mesh | Collision | Lumière | Interaction | Règle d'usage |
|---|---|---|---|---|---|
| `fontaine` | `Fountain_Basin_1` | oui | — | — | Repere de place : une par place, au centre ou sur un axe. |
| `abreuvoir` | `Trough_Stone_1` | oui | — | — | Pres des ecuries et des entrees de ville. |
| `puits` | `Well_Stone_1` | oui (pièce) | — | — | Puits a margelle et toit : cour, place de village, salle basse de donjon. |

### Lumière

| Identifiant | Mesh | Collision | Lumière | Interaction | Règle d'usage |
|---|---|---|---|---|---|
| `brasero_colonne` | `Brazier_Column_1` | oui | 10 m | — | Marque une entree ou un seuil important ; par paires. |
| `brasero_perche` | `Brazier_Pole_1` | oui | 9 m | — | Balise un chemin de nuit, tous les 15 a 25 m. |
| `torche_perche` | `Torch_Pole_1` | oui | 7 m | — | Balise legere : camps, sentiers, abords de donjon. |
| `lanterne` | `Lantern_Globe_1` | non | 6 m | — | Lumiere d'interieur ou de porche. |
| `feu_de_camp` | `Bonfire_Stack_1` | oui | 12 m | — | Point de repit : camps, salles de repos avant un boss. |

### Roches

| Identifiant | Mesh | Collision | Lumière | Interaction | Règle d'usage |
|---|---|---|---|---|---|
| `rocher_1` | `Rock_Medium_1` | oui | — | — | Rocher moyen ; varier lacet et echelle (0,7 a 1,6). |
| `rocher_2` | `Rock_Medium_2` | oui | — | — | Rocher moyen ; varier lacet et echelle (0,7 a 1,6). |
| `rocher_3` | `Rock_Medium_3` | oui | — | — | Rocher moyen ; varier lacet et echelle (0,7 a 1,6). |
| `rocher_mousse_1` | `Rock_Mossy_1` | oui | — | — | Rocher de foret ou de berge. |
| `rocher_mousse_2` | `Rock_Mossy_2` | oui | — | — | Rocher de foret ou de berge. |
| `aiguille_roche` | `Rock_Spire_1` | oui | — | — | Repere visible de loin ; annonce un lieu. |
| `arche_roche` | `Rock_Arch_1` | oui | — | — | Porte naturelle : cadre une vue ou une entree. |
| `menhir` | `Standing_Stone_1` | oui | — | — | Pierre dressee : balise d'un lieu ancien. |
| `stalagmite_1` | `Stalagmite_1` | oui | — | — | Concretions de grotte ; varier lacet et echelle (0,6 a 1,5). |
| `stalagmite_2` | `Stalagmite_2` | oui | — | — | Concretions de grotte ; alterner avec stalagmite_1. |
| `colonne_grotte` | `Stalagmite_Column_1` | oui | — | — | Colonne du sol au plafond d'une galerie de 4 m ; rythme une grotte. |
| `eboulis` | `Rubble_Pile_1` | oui | — | — | Effondrement : condamne un passage ou raconte une ruine. |

### Cristaux

| Identifiant | Mesh | Collision | Lumière | Interaction | Règle d'usage |
|---|---|---|---|---|---|
| `cristal_amas_1` | `Oracle_Crystal_Cluster_1` | oui | — | — | Amas de cristal translucide ; collision automatique. |
| `cristal_amas_2` | `Oracle_Crystal_Cluster_2` | oui | — | — | Grand amas de cristal translucide ; collision automatique. |
| `cristal_dalle` | `Oracle_Crystal_Slab_1` | oui | — | — | Lame de cristal dressee, visible de loin. |
| `cristal_eclat` | `Crystal_Shard_1` | oui | — | — | Eclat de cristal isole (1,2 m) : detail de grotte, par petits groupes. |
| `cristal_amas_petit` | `Crystal_Cluster_Small_1` | oui | — | — | Petit amas de cristal (1,6 m) hors salle de l'Oracle. |
| `cristal_amas_moyen` | `Crystal_Cluster_Medium_1` | oui | — | — | Amas de cristal moyen (2,6 m) hors salle de l'Oracle. |

### Donjon

| Identifiant | Mesh | Collision | Lumière | Interaction | Règle d'usage |
|---|---|---|---|---|---|
| `pilier_donjon` | `Dungeon_Pillar_1` | oui | — | — | Rythme une salle ; sert de couvert en combat. |
| `grille_donjon` | `Dungeon_Grate_1` | oui | — | — | Ferme une cellule ou un passage condamne. |
| `herse` | `Portcullis_1` | oui | — | — | Ferme un passage principal. |
| `cage` | `Cage_Large` | oui | — | — | Recit par le decor : prisonniers, betes. |
| `ossements` | `Bones_Scatter_1` | non | — | — | Recit par le decor : annonce un danger. Sans collision. |
| `chaine_crochet` | `Chain_Hook_1` | non | — | — | Detail de geole ou de boucherie. Sans collision. |
| `levier` | `Lever_Floor_1` | oui (pièce) | — | levier | Levier au sol : commande un objet lie (trappe, porte secrete, grille). |
| `dalle_pression` | `Pressure_Plate_1` | oui (pièce, marchable) | — | — | Dalle ronde marchable : declencheur au sol, dans l'axe d'un passage. |
| `pieux` | `Stake_Trap_1` | oui | — | — | Butte de pieux : interdit un recoin, borde une fosse. Infranchissable. |
| `cheval_de_frise` | `Cheval_De_Frise_1` | oui (pièce) | — | — | Barre un couloir de 3 m ou une breche. Infranchissable. |
| `trappe` | `Trapdoor_Floor_1` | oui (pièce, marchable) | — | trappe | Trappe au sol, marchable fermee : acces a l'etage du dessous. |
| `grille_sol` | `Floor_Grate_1` | oui (pièce, marchable) | — | — | Grille au sol marchable : egout, fosse, oubliette. |
| `treuil` | `Winch_1` | oui (pièce) | — | — | Treuil : pres d'une herse, d'un puits de mine, d'un pont-levis. |
| `hache_oscillante` | `Pendulum_Axe_1` | oui (pièce) | — | — | Portique en travers d'un couloir de 3 m ; montants solides, passage libre dessous. |
| `coffre_verrouille` | `Chest_Locked_1` | oui (pièce) | — | conteneur | Coffre a butin : fin de salle, recoin garde, jamais en plein passage. |
| `porte_secrete` | `Door_Secret_1` | oui (pièce) | — | — | Pan de mur pivotant : a poser dans l'alignement d'un mur de meme appareil. |
| `autel_pierre` | `Altar_Stone_1` | oui (pièce) | — | — | Autel a degres et cierges : chapelle, crypte, temple. |
| `autel_sacrifice` | `Altar_Sacrifice_1` | oui (pièce) | — | — | Dalle a rigole et vasque : culte sombre, salle de boss. |
| `sarcophage` | `Sarcophagus_1` | oui (pièce) | — | — | Tombeau de pierre : crypte, par rangees ou en piece maitresse. |
| `cercueil` | `Coffin_Wood_1` | oui (pièce) | — | — | Cercueil de bois : crypte pauvre, charnier, atelier de fossoyeur. |
| `stele_decompte` | `Tally_Stele_1` | oui (pièce) | — | — | Stele des objectifs : une par carte instanciee, pres de l'arrivee. |
| `piedestal` | `Pedestal_Stone_1` | oui (pièce) | — | — | Socle de pierre : porte une statue, une orbe, un coffret. |
| `carcan` | `Stocks_1` | oui (pièce) | — | — | Carcan : place publique, cour de prison, entree de geole. |
| `poteau_flagellation` | `Whipping_Post_1` | oui (pièce) | — | — | Poteau a chaines : cour de caserne, salle de chatiment. |
| `bloc_attache` | `Shackle_Block_1` | oui (pièce, chaînes passables) | — | — | De de pierre et fers au sol : fond de cellule, cale de navire. |
| `boulet_forcat` | `Ball_Chain_1` | non | — | — | Boulet et chaine au sol : detail de cellule. Sans collision. |
| `grille_cellule` | `Cell_Bars_1` | oui (pièce) | — | — | Panneau de barreaux de 2 m : en file pour fermer une geole. |
| `porte_cellule` | `Cell_Door_1` | oui (pièce) | — | — | Porte a barreaux : dans l'alignement des grilles de cellule. |
| `bat_flanc` | `Prison_Cot_1` | oui (pièce) | — | lit (1 place) | Couchette de prisonnier : une par cellule, contre un mur. |
| `litiere_paille` | `Straw_Pile_1` | non | — | — | Paille au sol : cellule, ecurie, coin de dortoir. Sans collision. |
| `seau_geole` | `Bucket_Slop_1` | oui (pièce) | — | — | Seau : coin de cellule, pres d'un puits. |
| `cage_gibet` | `Gibbet_Cage_1` | oui (pièce : mât et cage) | — | — | Potence et cage a squelette : carrefour, entree de forteresse, cour. |
| `chevalet` | `Torture_Rack_1` | oui (pièce) | — | — | Chevalet : piece maitresse d'une salle de question. |
| `table_question` | `Torture_Table_1` | oui (pièce) | — | — | Table a sangles et outils : salle de question, laboratoire. |
| `vierge_fer` | `Iron_Maiden_1` | oui (pièce) | — | — | Vierge de fer entrouverte : contre un mur de salle de question. |
| `guillotine` | `Guillotine_1` | oui (pièce) | — | — | Guillotine : place d'execution, cour de prison. |
| `billot` | `Execution_Block_1` | oui (pièce) | — | — | Billot, hache et panier : place d'execution, cour. |
| `roue_supplice` | `Breaking_Wheel_1` | oui (pièce : mât) | — | — | Roue en tete de mat : bord de route, place, rempart. |
| `brasero_bourreau` | `Brazier_Irons_1` | oui (pièce) | — | — | Brasero et fers a marquer : salle de question, forge de geole. |
| `tas_cranes` | `Skull_Pile_1` | oui (pièce) | — | — | Tas de cranes : ossuaire, antre, pied d'autel sombre. |
| `squelette_gisant` | `Skeleton_Lying_1` | non | — | — | Squelette au sol : cellule oubliee, couloir, piege. Sans collision. |
| `squelette_enchaine` | `Skeleton_Chained_1` | oui (pièce) | — | — | Pilier et squelette pendu aux fers : geole, oubliette. |
| `empale` | `Impaled_Skeleton_1` | oui (pièce) | — | — | Pal et squelette : avertissement a l'entree d'un territoire. |
| `tetes_piques` | `Head_Pikes_1` | oui (pièce) | — | — | Trois cranes sur piques : porte de camp, rempart, carrefour. |
| `corps_linceul` | `Corpse_Shroud_1` | oui (pièce, marchable) | — | — | Corps cousu dans un drap : morgue, crypte, charnier. Marchable. |
| `bocaux_organes` | `Organ_Jars_1` | oui (pièce) | — | — | Trois bocaux sur planchette : etagere, table de laboratoire. |
| `cercle_rituel` | `Ritual_Circle_1` | non (dalle de 5 cm) | — | — | Cercle grave de 4 m et ses cinq bougies : salle de rite, antre de mage. Marchable. |
| `pierre_runique` | `Rune_Stone_1` | oui (pièce) | — | — | Dalle dressee aux signes lumineux : seuil, carrefour de galeries, lieu ancien. |
| `obelisque_runique` | `Rune_Obelisk_1` | oui (pièce) | — | — | Obelisque de 4 m a pointe de cristal : centre de salle haute, parvis. |
| `orbe_socle` | `Orb_Pedestal_1` | oui (pièce) | — | — | Orbe lumineuse sur colonne a griffes : cabinet de mage, salle d'enigme. |
| `pylone_cristal` | `Crystal_Pylon_1` | oui (pièce) | — | — | Pile maconnee portant un cristal : par paires ou en cercle autour d'un rite. |
| `lutrin_grimoire` | `Lectern_Grimoire_1` | oui (pièce) | — | — | Lutrin et grand livre ouvert : bibliotheque, autel, laboratoire. |
| `chaudron` | `Cauldron_Witch_1` | oui (pièce) | — | — | Chaudron sur son feu : laboratoire, antre de sorciere, cuisine sombre. |
| `idole_pierre` | `Idol_Stone_1` | oui (pièce) | — | — | Figure assise a cornes, yeux de cristal : niche, fond de temple. Aucune figure du lore. |
| `coupe_offrandes` | `Offering_Bowl_1` | oui (pièce) | — | — | Vasque d'offrandes sur pied : devant une idole, un autel. |
| `encensoir` | `Incense_Burner_1` | oui (pièce) | — | — | Encensoir pendu a son trepied : temple, crypte, chambre de rite. |
| `totem_os` | `Bone_Totem_1` | oui (pièce) | — | — | Mat aux cranes et os lies : camp sauvage, antre, seuil interdit. |
| `bassin_divination` | `Scrying_Basin_1` | oui (pièce) | — | — | Bassin d'eau calme cercle de laiton : salle d'oracle, cabinet de mage. |
| `arche_runique` | `Rune_Arch_1` | oui (pièce) | — | — | Arche de pierre gravee, passage libre de 2 m : seuil d'une salle de rite. |
| `bougies_sol` | `Candle_Cluster_1` | non | — | — | Bougies fondues au sol : coin de rite, pied d'autel. Sans collision. |
| `crane_bougeoir` | `Skull_Candle_1` | non | — | — | Crane coiffe d'une bougie : table, autel, rebord. Sans collision. |
| `coffret_reliquaire` | `Relic_Casket_1` | oui (pièce) | — | — | Coffret d'or sur coussin et socle : tresor de chapelle, salle de relique. |
| `banniere_rite` | `Ritual_Banner_1` | oui (pièce) | — | — | Banniere rouge a motif neutre sur hampe : de part et d'autre d'un autel. |
| `rouleaux_sorts` | `Spell_Scrolls_1` | non | — | — | Rouleaux epars au sol : cabinet fouille, bibliotheque. Sans collision. |
| `pierres_invocation` | `Summoning_Stones_1` | oui (pièce) | — | — | Cinq pierres levees en cercle de 3,6 m : lieu d'invocation ; on passe entre elles. |
| `brasero_froid` | `Magic_Brazier_1` | oui (pièce) | — | — | Coupe de pierre a flamme froide : allee de temple, salle de garde magique. |
| `table_astrale` | `Star_Table_1` | oui (pièce) | — | — | Table ronde a carte du ciel : observatoire, cabinet de mage. |
| `borne_garde` | `Ward_Stone_1` | oui (pièce) | — | — | Borne a signe lumineux : en cercle pour delimiter un lieu protege. |
| `oratoire` | `Shrine_Stone_1` | oui (pièce) | — | — | Petit oratoire de pierre a fronton : bord de galerie, carrefour, cour. |

### Nature de grotte (lot C4)

| Identifiant | Mesh | Collision | Lumière | Interaction | Règle d'usage |
|---|---|---|---|---|---|
| `stalactite` | `Stalactite_1` | non (suspendu) | — | — | Concretion pendue a la voute : grottes, galeries naturelles. Suspendue (PlaceHanging). |
| `rideau_stalactites` | `Stalactite_Cluster_1` | non (suspendu) | — | — | Rideau de stalactites sous 2,4 m de voute. Suspendu (PlaceHanging). |
| `colonne_brisee` | `Cave_Column_Broken_1` | oui (pièce) | — | — | Souche de colonne de grotte et ses morceaux : salle naturelle, eboulement. |
| `rocher_moussu` | `Boulder_Moss_1` | oui (pièce) | — | — | Gros bloc coiffe de mousse : grotte humide, bord d'eau souterraine. |
| `champignon_geant` | `Mushroom_Giant_1` | oui (pièce) | — | — | Champignon de 2 m a pastilles lumineuses : grotte profonde ; on passe sous le chapeau. |
| `champignons_lumineux` | `Mushroom_Glow_Cluster_1` | non | — | — | Touffe de petits champignons lumineux : balise douce d'un chemin de grotte. Sans collision. |
| `racines_pendantes` | `Roots_Hanging_1` | non (suspendu) | — | — | Racines qui percent la voute : galerie sous une foret. Suspendues (PlaceHanging). |
| `vasque_grotte` | `Cave_Pool_1` | non | — | — | Flaque d'eau claire de 3 m dans son bourrelet de calcite. Marchable, sans collision. |
| `cocon_suspendu` | `Cocoon_Hanging_1` | non (suspendu) | — | — | Proie emmaillotee pendue a la voute : antre d'araignees. Suspendu (PlaceHanging). |
| `nid_geant` | `Nest_Giant_1` | oui (pièce) | — | — | Nid de 2,3 m et ses trois oeufs : aire de creature, corniche, fond de grotte. |

### Décor mural et objets suspendus (lot C5)

| Identifiant | Mesh | Collision | Lumière | Interaction | Règle d'usage |
|---|---|---|---|---|---|
| `levier_mural` | `Wall_Lever_1` | non (mural) | — | — | Levier de decor fixe au mur (non actionnable ; le levier actionnable est PlaceLever). Mural (PlaceOnWall). |
| `poulie` | `Pulley_Hanging_1` | non (suspendu) | — | — | Poulie et sa corde : au-dessus d'un puits, d'une trappe, d'un monte-charge. Suspendue (PlaceHanging). |
| `anneau_mural` | `Wall_Ring_1` | non (mural) | — | — | Anneau de fer scelle : geole, ecurie, quai. Mural (PlaceOnWall). |
| `fers_muraux` | `Wall_Shackles_1` | non (mural) | — | — | Deux chaines a bracelets : geole, salle de question. Muraux (PlaceOnWall). |
| `torchere_murale` | `Wall_Torch_Bracket_1` | non (mural) | 6 m | — | Torche dans sa bague de fer, avec sa lumiere : couloirs, salles. Murale (PlaceOnWall). |
| `banniere_murale` | `Wall_Banner_1` | non (mural) | — | — | Banniere rouge a losange neutre : salle de garde, temple. Murale (PlaceOnWall). |
| `tapisserie` | `Wall_Tapestry_1` | non (mural) | — | — | Grande tapisserie a losanges : salle noble, chambre. Murale (PlaceOnWall). |
| `panoplie` | `Wall_Shield_Arms_1` | non (mural) | — | — | Bouclier et deux epees croisees : caserne, salle d'armes. Murale (PlaceOnWall). |
| `chaine_pendante` | `Hanging_Chain_1` | non (suspendu) | — | — | Chaine de 2,4 m a crochet : boucherie, geole, salle de question. Suspendue (PlaceHanging). |
| `cage_suspendue` | `Hanging_Cage_1` | non (suspendu) | — | — | Cage ronde au bout de sa chaine : geole, repaire. Suspendue (PlaceHanging). |

### Artisanat et alchimie (lot C6)

| Identifiant | Mesh | Collision | Lumière | Interaction | Règle d'usage |
|---|---|---|---|---|---|
| `table_alchimie` | `Alchemy_Table_1` | oui (pièce) | — | — | Table chargee de fioles et d'un rechaud : laboratoire, officine. |
| `mortier` | `Mortar_Pestle_1` | oui (pièce) | — | — | Grand mortier de pierre et son pilon : laboratoire, herboristerie. |
| `etagere_fioles` | `Potion_Shelf_1` | oui (pièce) | — | — | Meuble a quatre tablettes de fioles et de livres : contre un mur de laboratoire. |
| `sechoir_herbes` | `Herb_Rack_1` | oui (pièce) | — | — | Bottes d'herbes pendues a secher : herboristerie, cuisine, laboratoire. |
| `athanor` | `Athanor_1` | oui (pièce) | — | — | Fourneau d'alchimiste en brique : piece maitresse d'un laboratoire. |
| `cuve_specimen` | `Specimen_Tank_1` | oui (pièce) | — | — | Cuve de verre a specimen : laboratoire interdit, cabinet de curiosites. |
| `meule` | `Grindstone_1` | oui (pièce) | — | — | Meule a aiguiser sur chevalet : forge, caserne, atelier. |
| `soufflet` | `Bellows_1` | oui (pièce) | — | — | Soufflet de forge sur chevalet : pres d'un foyer ou d'un athanor. |
| `creuset` | `Crucible_Stand_1` | oui (pièce) | — | — | Creuset rougeoyant sur trepied : laboratoire, fonderie. |
| `caisse_reactifs` | `Reagent_Crate_1` | oui (pièce) | — | — | Caisse ouverte de fioles et de sachets : reserve de laboratoire. |
| `alambic` | `Alembic_1` | non | — | — | Alambic du kit : a poser sur une table de laboratoire. Sans collision. |
| `etabli` | `Workbench` | oui | — | — | Etabli du kit : atelier, forge, caserne. |
| `enclume` | `Anvil` | oui | — | — | Enclume du kit : forge, atelier d'armurier. |

### Guerre (lot C7)

| Identifiant | Mesh | Collision | Lumière | Interaction | Règle d'usage |
|---|---|---|---|---|---|
| `ratelier_armes` | `Weapon_Rack_Floor_1` | oui (pièce) | — | — | Ratelier garni de lances et d'epees : caserne, salle de garde. |
| `pile_boucliers` | `Shield_Stack_1` | oui (pièce) | — | — | Boucliers ronds appuyes sur un chevalet : caserne, armurerie. |
| `baril_fleches` | `Arrow_Barrel_1` | oui (pièce) | — | — | Tonnelet de fleches : rempart, pas de tir, caserne. |
| `cible_tir` | `Archery_Target_1` | oui (pièce) | — | — | Cible de paille sur trepied : cour d'exercice. |
| `table_guerre` | `War_Table_1` | oui (pièce) | — | — | Table de guerre a carte et pions : salle du commandement. |
| `etendard` | `War_Standard_1` | oui (pièce) | — | — | Haut etendard raye (motif neutre) : entree de camp, cour de caserne. |
| `faisceau_lances` | `Spear_Bundle_1` | oui (pièce) | — | — | Gerbe de sept lances dressees : camp, poste de garde. |
| `porte_armure` | `ArmorStand_1` | oui | — | — | Porte-armure du kit : armurerie, chambre d'officier. |
| `mannequin` | `Dummy` | oui | — | — | Mannequin d'exercice du kit : cour d'entrainement. |
| `tambour_guerre` | `WarDrum_1` | oui | — | — | Tambour de guerre du kit : camp, place d'armes. |
| `baliste` | `Ballista_1` | oui | — | — | Baliste du kit (3,6 m) : rempart, camp de siege. |
| `mantelet` | `Mantlet_1` | oui | — | — | Mantelet de siege du kit : camp, abords d'un rempart. |

### Aquatique (lot C8)

| Identifiant | Mesh | Collision | Lumière | Interaction | Règle d'usage |
|---|---|---|---|---|---|
| `grille_egout` | `Sewer_Grate_1` | non | — | — | Grille au ras du sol sur une eau noire : egouts, cours, geoles. Marchable, sans collision. |
| `bouche_evacuation` | `Drain_Pipe_1` | non (mural) | — | — | Gueule de tuyau qui deverse un filet d'eau : egouts, citernes. Murale (PlaceOnWall, a 0 m du sol). |
| `citerne` | `Cistern_1` | oui (pièce) | — | — | Grande cuve ronde pleine d'eau, a demi couverte : cave, cour de forteresse. |
| `vanne` | `Sluice_Gate_1` | oui (pièce) | — | — | Vanne de bois a volant : canal, egout, entree d'eau. |
| `barque_echouee` | `Rowboat_Wreck_1` | oui (pièce) | — | — | Barque eventree et sa rame : rive souterraine, greve. |
| `pieu_amarrage` | `Mooring_Post_1` | oui (pièce) | — | — | Pieu a cordage et anneau : quai, ponton, rive. |
| `ancre` | `Anchor_1` | oui (pièce) | — | — | Grande ancre plantee debout : quai, epave, decor de port. |
| `corail` | `Coral_Cluster_1` | oui (pièce) | — | — | Massif de corail rouge sur son rocher : grotte marine, fond noye. |
| `coquillage_geant` | `Shell_Giant_1` | oui (pièce) | — | — | Benitier geant entrouvert sur sa perle : grotte marine, tresor. |
| `passerelle_planches` | `Plank_Bridge_1` | oui (pièce, marchable) | — | — | Passerelle de 3,2 m, marchable : par-dessus un canal, une faille, une eau basse. |

### Remplissage de sol (lot C9)

| Identifiant | Mesh | Collision | Lumière | Interaction | Règle d'usage |
|---|---|---|---|---|---|
| `planches_brisees` | `Debris_Planks_1` | non | — | — | Planches cassees en tas : remplissage de sol. Sans collision. |
| `poterie_brisee` | `Broken_Pottery_1` | non | — | — | Fond de jarre et tessons : remplissage de sol. Sans collision. |
| `gravats` | `Rubble_Small_1` | non | — | — | Pierres et eclats de maconnerie : pied de mur, salle effondree. Sans collision. |
| `tas_chiffons` | `Rags_Pile_1` | non | — | — | Hardes entassees : geole, taudis, campement. Sans collision. |
| `caisse_eventree` | `Broken_Crate_1` | oui (pièce) | — | — | Caisse defoncee et ses planches : reserve pillee, cave. |
| `tonneau_eventre` | `Broken_Barrel_1` | oui (pièce) | — | — | Fut couche ouvert et ses douves : cave, taverne ravagee. |
| `poutre_tombee` | `Fallen_Beam_1` | oui (pièce) | — | — | Poutre calcinee tombee sur des gravats : ruine, salle incendiee. |
| `tas_chaines` | `Chain_Pile_1` | non | — | — | Chaine lovee au sol : geole, quai, forge. Sans collision. |
| `tas_pieces` | `Coin_Pile` | non | — | — | Petit tas de pieces du kit : sur une table, un coffre, un autel. Sans collision. |

Objet **suspendu** : son mesh a le sommet en haut ; `PlaceHanging` l'accroche à la voûte.
Objet **mural** : son dos est du côté du mur ; `PlaceOnWall` le plaque et le tourne vers la salle.
Dans un kit, ces deux poses s'écrivent avec `KitMount::Ceiling` et `KitMount::Wall` (§9).

### Escaliers

| Identifiant | Mesh | Collision | Lumière | Interaction | Règle d'usage |
|---|---|---|---|---|---|
| `escalier_module` | `Stairs_Exterior_Straight` | oui (pièce) | — | — | Module de volee : passer par PlaceStairFlight, pas a la main. |
| `escalier_colimacon` | `Stair_Spiral_1` | oui | — | — | Decor de tour (non gravissable aujourd'hui). |
| `echelle` | `Ladder_Wood_1` | non | — | — | Decor (non gravissable aujourd'hui). Sans collision. |

### Clôtures

| Identifiant | Mesh | Collision | Lumière | Interaction | Règle d'usage |
|---|---|---|---|---|---|
| `cloture_bois` | `Prop_WoodenFence_Single` | oui (pièce) | — | — | Cloture basse de 2 m : champs, enclos ; boite fine du catalogue de pieces. |
| `grille_fer` | `Fence_Iron_Spear_1` | oui | — | — | Cloture de cimetiere, de jardin clos. |
| `pieu_palissade` | `Palisade_Stake_1` | oui | — | — | Palissade de camp ; poser serre. |
## 5. Format `world.blockers` (zone.json)

Clé additive, lue par le client seul ; absente = aucun bloqueur.

| Champ | Sens |
|---|---|
| `count` | nombre de bloqueurs ; entrées `0`, `1`, … |
| `id` | identifiant (journaux) |
| `x`, `z` | centre du rectangle au sol, coordonnées globales (m) |
| `axis_x`, `axis_z` | axe long, unitaire |
| `half_along`, `half_thick` | demi-longueur et demi-épaisseur (m) |
| `y`, `height` | altitude du bas et hauteur (m) |

Le client en fait une boîte de collision orientée, barrière latérale pure, dans le
collisionneur de la cellule (`Engine::AppendCellBlockers`, `src/client/app/EngineCells.cpp`).

**Vérification par le shard (10/12/2026).** Les mêmes rectangles sont écrits, pour toute la
carte, dans `world/<monde>/blockers.json` (fichier du shard seul : `schema_version`, `world`,
`blocker_count`, `blockers[]` avec les champs ci-dessus). Le shard refuse tout déplacement qui
entre dans un mur ou le traverse et ramène le personnage à sa dernière position valide
(`src/shardd/world/WorldBlockers.h`, branché dans `ServerApp::HandleInput`).

| Règle | Détail |
|---|---|
| Murs vérifiés | hauteur de 2 m ou plus. Un garde-corps bas (franchissable en sautant) reste tenu par le client seul |
| Départ dans un mur | jamais refusé (réapparition, téléport : on peut toujours en sortir) |
| Maître de jeu en vol | non vérifié |
| Fichier absent | aucun mur vérifié (non bloquant au démarrage) |

**Débogage.** La commande locale `/murs` affiche ou masque le contour des murs invisibles à
moins de 60 m : rouge pour un mur vérifié par le shard, jaune pour un garde-corps bas
(`Engine::RenderBlockerDebugImGui`). Rien n'est envoyé au serveur.

## 6. Décompte de donjon (objectifs d'une carte instanciée)

Le décompte est déclaré dans les données, pas dans le générateur : clé `objectives` du
modèle, dans `game/data/world/instances/instance_templates.json` (lu par le shard seul).

```json
{
  "id": "salle_echos", "world": "interieurs", "capacity": 5,
  "success_event": "kill:170",
  "objectives": [
    { "event": "encounter:choeur_fele:done", "count": 1, "label": "Chœur fêlé réduit au silence" },
    { "event": "salle_echos:enigme", "count": 1, "label": "Énigme des Archives" },
    { "event": "kill:170", "count": 1, "label": "Gardien des Échos" }
  ],
  "fail": [ { "type": "timer", "seconds": 600, "after_event": "enter:arene" } ],
  "objectives_required": false,
  "exploit": { "code": "exploit_…", "title": "…" }
}
```

| Clé | Sens |
|---|---|
| `objectives[]` | 8 objectifs au plus. `event` : événement compté — `kill:<archétype>` (mort d'une créature de l'exemplaire), événement d'un objet à deux états (clé `event`, §8), `encounter:<id>:<phase>` ou `encounter:<id>:done` (rencontre) ; `count` : nombre demandé (1 à 9999) ; `label` : texte montré au joueur. |
| `fail[].after_event` | Sur une condition `timer` : la minuterie ne part qu'au premier signalement de cet événement (ex. zone d'entrée d'une arène). Absent : elle part à l'ouverture de l'exemplaire. |
| `objectives_required` | `false` (défaut) : les objectifs sont un défi facultatif, le succès reste fixé par `success_event`. `true` : tous les objectifs sont exigés, plus `success_event` s'il existe, dans n'importe quel ordre. |
| `exploit` | Exploit débloqué aux joueurs présents quand l'exemplaire réussit avec tous ses objectifs atteints. Le code doit exister dans la table `exploits` (migration SQL) et dans la collection `exploits` du lore. |

Fonctionnement :

- le shard compte les événements par exemplaire (`InstanceDirectory::ReportEvent`) et envoie
  le décompte aux joueurs présents à l'entrée, à chaque avancement et à l'issue
  (message `InstanceProgress`, 110) ;
- le client affiche un suivi dans la colonne de droite, sous le suivi de quêtes
  (`Engine::RenderInstanceTrackerImGui`, emplacement `ComputeInstanceTrackerAnchor` ; 09/12/2026 : il ne
  couvre plus le centre de la vue) : nom de la salle et « atteints / total », une ligne par objectif, issue ;
  un clic sur son titre le replie ; il disparaît à la sortie ;
- le compteur est commun au groupe : un joueur qui rejoint l'exemplaire reçoit l'état en cours.

Première salle équipée : la salle des Échos (objectifs facultatifs, sans exploit ; minuterie lancée à l'arène).

## 7. Sièges (s'asseoir)

Tout meuble d'assise du catalogue (`chaise`, `chaise_gothique`, `fauteuil`, `tabouret`,
`banc`, `trone_bois`) posé dans une cellule reçoit automatiquement ses places, quel que
soit le lieu qui l'a posé et la fonction utilisée : l'écriture de la cellule appelle
`AppendSeatsFromScatter`, qui parcourt le décor.

- Une place par meuble, trois pour le banc. Le joueur regarde vers +Z local du mesh (le
  dossier des chaises du kit est en -Z). Un meuble renversé (inclinaison non nulle) n'a
  pas de place.
- `PlaceSeat(w, position, direction)` pose une place à la main (rebord, souche, marche).
- Données : un siège est un interactible de `zone.json` sans mesh
  (`world.interactables.<i>.seat`, `seat_dir_x`, `seat_dir_z`, `seat_y_offset`,
  `seat_height`), lu par le client seul.
- `seat_height` (FIX.22) : dessus de l'assise au-dessus du sol, mesuré sur le mesh
  (`SeatLayoutOf`). Le client place alors les pieds pour que le bassin de la pose « Sit » de
  l'avatar (calculé sur son squelette, toutes races) tombe au-dessus du centre de l'assise.
  Absent (rebord, souche posés à la main) : pieds au sol, décalés de `seat_y_offset`.

PNJ sur une plate-forme (playtest du 18/12/2026) : un PNJ fixe posé sur un sol marchable
plus haut que le relief (dais de l'Oracle, estrade) porte `world.interactables.<i>.ground_offset`
(m, `InteractableDef::groundOffsetM`), hauteur de ses pieds au-dessus du relief ; le client
l'ajoute à son avatar, à son cylindre de collision, à sa plaque de nom et à sa rune de quête.
Absent ou 0 : pieds sur le relief.

En jeu : près d'une place libre, la touche d'interaction (E) assoit le personnage. Il
glisse vers l'assise à la vitesse de marche (un saut de position serait refusé par les
règles de mouvement du shard), y reste sans physique avec l'emote « Sit », et se relève au
premier déplacement ou saut. Une place occupée par un autre joueur est refusée.

Les autres joueurs voient le personnage assis : le rôle de l'emote part sur l'octet d'état
d'animation (`kAvatarAnimEmoteRoleBase`, `src/shared/network/ReplicationTypes.h`). Le shard
relaie cet octet sans l'interpréter ; aucun changement serveur. Cela vaut aussi pour les
emotes tapées (`/sit`, `/kneel`, `/talk`…), jusque-là montrées aux autres comme une danse.

Ajouter un meuble d'assise : une ligne au catalogue avec l'interaction `Seat`, et sa hauteur
d'assise dans `SeatLayoutOf` (`Toolbox.cpp`), avec ses places s'il en a plusieurs.

### Lits (s'allonger)

Les lits du catalogue (`lit`, `lit_paillasse`, `lit_baldaquin`, `bat_flanc`) reçoivent leurs
places de la même façon : l'écriture de la cellule parcourt le décor.

| Lit | Places | Tête |
|---|---|---|
| `lit`, `lit_baldaquin` | 2, côte à côte | côté oreillers / chevet (-Z local) |
| `lit_paillasse` | 1 | à l'opposé de la couverture (-X local) |
| `bat_flanc` | 1 | -Z local |

- En jeu : près d'un lit, E allonge le personnage sur le matelas ; il se relève au premier
  déplacement ou saut. Une place occupée est refusée. Commande libre : `/lie` ou `/allonge`.
- Données : même interactible que le siège, avec `seat_pose` = `"lie"` et `seat_y_offset` =
  hauteur du matelas. `seat_dir_x`, `seat_dir_z` vont de l'oreiller au pied du lit.
- Animation : la bibliothèque n'a pas de pose couchée ; le rôle « Lie » tient la dernière pose
  de la chute, sur le dos (`MakeHeldPoseClip`, `src/client/render/skinned/AnimationClip.h`).
- Les autres joueurs voient le personnage allongé (rôle « Lie » ajouté en fin de
  `kAvatarEmoteRoles`) ; un client plus ancien le voit debout.
- Ajouter un lit : une ligne au catalogue avec l'interaction `Bed`, et ses places dans
  `SeatLayoutOf` (nombre, écart, direction, décalage vers le pied, hauteur du matelas).

## 8. Objets à deux états (levier, herse, trappe, coffre, zone)

Un objet à deux états est fermé ou ouvert. Le shard tient l'état, tous les joueurs présents le voient.

### Outils

Tous prennent un `MechanismSpec` : `id` (unique dans la carte), `name` (invite et journaux), `p`, `groundY`,
`yawDeg`, et facultativement `event` (événement signalé à la carte instanciée à l'ouverture), `notice` (message aux
joueurs présents) et `resetSeconds` (monde persistant : refermé après ce délai, 0 = jamais).

| Outil | Pose | Ouverture |
|---|---|---|
| `PlaceLever(w, spec, opens)` | levier au sol | par le joueur (E) ; ouvre aussi chaque mécanisme de `opens` |
| `PlaceGate(w, spec, largeur, sequence)` | herse en travers d'un passage ; fermée, elle bloque sur `largeur` mètres | par un levier, par une suite ordonnée de leviers (`sequence`, énigme : une erreur remet tout à zéro), ou par le joueur si rien ne la commande |
| `PlaceTrapdoor(w, spec)` | trappe au sol, marchable | par un levier ou par le joueur ; rend franchissable le passage qui l'exige |
| `PlaceLootChest(w, spec, source, partage)` | coffre | par le joueur, une fois ; donne le butin de `source` (`loot/loot_tables.txt`) selon le partage (voir « Petit coffre, gros coffre ») |
| `PlaceTriggerZone(w, spec, rayon)` | rien de visible | seule, au premier joueur vivant entré dans `rayon` |
| `PassageSpec::requiresMechanism` | — | le passage n'est franchi que si ce mécanisme est ouvert (descente d'une trappe, raccourci derrière un levier) |

Règles de pose :

- la herse mesure 4 m × 5,94 m à l'échelle 1 et s'agrandit avec `largeur` : au-delà de 8 m elle dépasse 12 m de
  haut. Dans un couloir large, rétrécir la baie par deux pans de paroi (voir `GateFrame` dans `OracleEchoHall.cpp`) ;
- `spec.yawDeg` d'une herse aligne son axe X sur la largeur du passage : `YawAlong(direction du mur)` ;
- un passage gardé par une trappe téléporte dès qu'on marche dessus une fois la trappe ouverte : poser la trappe
  hors du chemin principal, et prévoir le passage de retour ;
- l'arrivée d'un passage doit être à plus de son rayon + 2 m de tout autre déclencheur (pas de boucle) ;
- l'écriture de la cellule appelle `FinalizeMechanisms` : une herse ou une trappe commandée par un levier n'est plus
  proposée à la touche d'interaction.

### Données

`world/<carte>/mechanisms.json` — généré, lu par le shard seul (`src/shardd/world/Mechanisms.h`) :

| Clé | Sens |
|---|---|
| `id`, `name`, `kind` | `kind` : `lever`, `gate`, `trapdoor`, `chest`, `zone` |
| `x`, `y`, `z`, `radius_m` | position globale ; portée d'interaction ou rayon de la zone |
| `opens` | levier : mécanismes ouverts avec lui |
| `sequence` | herse ou trappe : leviers exigés dans cet ordre |
| `loot_source` | coffre : source de `loot/loot_tables.txt` |
| `loot_share` | coffre : `"roll"` = gros coffre (butin tiré en groupe) ; absent = petit coffre (butin personnel) |
| `event`, `notice`, `reset_seconds` | événement, message, délai de fermeture |

`zone.json`, `world.interactables.<i>` — généré, lu par le client seul :

| Clé | Sens |
|---|---|
| `mechanism` | identifiant du mécanisme |
| `mechanism_usable` | le joueur peut l'actionner (invite E) |
| `mesh`, `mobile_mesh` | partie fixe (absente pour une herse) et partie mobile |
| `motion` | `rotate` (pivot sur la charnière) ou `lift` (levée verticale) |
| `hinge_x`, `hinge_y`, `hinge_z`, `hinge_axis`, `travel` | charnière (repère du mesh, m), axe `x` ou `z`, course en degrés ou en mètres à l'échelle 1 |
| `solid` | la partie fixe bloque le passage (défaut : oui) |
| `gate_half_width`, `gate_height` | herse : mur invisible tant qu'elle est fermée |

`passages.json` : clé `requires_mechanism`.

### Fonctionnement

- Le joueur appuie sur E : le client envoie `mechanism:<id>` par la demande de dialogue existante ; le shard vérifie
  la portée, change l'état, signale l'événement, donne le butin.
- Le shard diffuse l'état par le message `MechanismState` (111, fiable) : état complet à l'entrée dans une carte,
  puis les changements. Pas de changement de `kProtocolVersion` : un ancien client ignore le message.
- Le client affiche la partie mobile dans sa pose fermée ou ouverte (deux poses calculées au chargement) et retire
  le mur d'une herse levée.
- États tenus par exemplaire de carte instanciée (remis à zéro à chaque nouvel exemplaire) ; dans le monde
  persistant, un mécanisme se referme après `reset_seconds`.

Limites : pas d'animation entre les deux poses ni de son ; la collision d'une herse est vérifiée par le client
seul (comme les autres bloqueurs).

### Meshes

Un objet à deux états existe en trois meshes, tous dans le même repère :

| Objet | Mesh entier (décor fixe) | Partie fixe | Partie mobile | Charnière (repère glTF du mesh, m) | Axe | Course |
|---|---|---|---|---|---|---|
| Levier | `Lever_Floor_1` | `Lever_Floor_1_Base` | `Lever_Floor_1_Arm` | (0 ; 0,33 ; 0) | X | 48° |
| Trappe | `Trapdoor_Floor_1` | `Trapdoor_Floor_1_Base` | `Trapdoor_Floor_1_Leaf` | (-0,72 ; 0,075 ; 0) | Z | 105° |
| Coffre | `Chest_Locked_1` | `Chest_Locked_1_Base` | `Chest_Locked_1_Lid` | (0 ; 0,5 ; 0,34) | X | 100° |
| Herse | `Portcullis_1` | — | `Portcullis_1` | — | levée | 5,2 m |

- Le mesh entier sert de décor fixe (objet qui ne s'ouvre pas) : c'est lui que pose `Place`.
- Les deux parties sont construites par le même constructeur que l'objet entier
  (`decor_props.py`, clé `part` du registre : `base` ou `mobile`) ; `build_decor.py` ne les
  recentre pas, la charnière tombe donc au même endroit dans les deux fichiers.
- Collision : partie fixe solide, bras de levier et couvercle passables, vantail de trappe
  marchable tant qu'il est fermé (`building_pieces.json`).

### Rencontres

Les boss à phases et les groupes liés ne se posent pas dans le générateur : on pose les créatures (spawners), et
`game/data/encounters/encounters.json` décrit leur comportement par archétype (phases par seuil de vie, renforts,
bouclier, incantation à interrompre, vagues, groupe lié). Format dans l'en-tête de
`src/shardd/gameplay/encounter/EncounterRuntime.h` ; exemple dans [`SALLE_DES_ECHOS.md`](SALLE_DES_ECHOS.md) §2.

### Petit coffre, gros coffre (décision du propriétaire du 08/12/2026)

| Situation | Partage | Ce que fait le shard |
|---|---|---|
| Quête jouée seul, ou coffre du monde persistant | — | pas de question : le butin va au joueur qui ouvre |
| Groupe, petit coffre (`LootShare::Personal`, défaut, échelle 0,7) | à chacun le sien | la table est tirée une fois par joueur vivant présent |
| Groupe, gros coffre (`LootShare::Roll`, échelle 1) | tirage | la table est tirée une fois ; chaque objet est proposé à tous les joueurs vivants présents |

Tirage d'un objet de gros coffre (`src/shardd/loot/LootRolls.h`, `src/shardd/app/ServerAppLootRolls.cpp`) :

1. Chaque joueur répond « J'ai besoin », « J'ai envie » ou « Je passe » (fenêtre de tirage, 60 s).
2. Ceux qui ont besoin sont prioritaires. S'ils sont plusieurs, le shard tire un nombre de 1 à 100
   pour chacun : le plus petit nombre l'emporte (ex æquo : nouveau tirage entre eux).
3. Si personne n'a besoin, ceux qui ont envie deviennent prioritaires, avec le même tirage.
4. Si tout le monde passe, personne ne reçoit l'objet.
5. Un joueur qui ne répond pas à temps, se déconnecte ou quitte la carte passe.

Messages : `LootRollOffer` (113) et `LootRollResult` (114), shard → client ; la réponse du joueur
est un `TalkRequest` « `lootroll:<tirage>:<choix>` » (0 passe, 1 envie, 2 besoin).

```cpp
tb::PlaceLootChest(w, coffre, 9010);                         // petit coffre : à chacun le sien
tb::PlaceLootChest(w, tresor, 9011, tb::LootShare::Roll);    // gros coffre : butin tiré
```

## 9. Kits d'ambiance

Un kit meuble une pièce d'un seul appel. C'est un **plan** : une liste d'outils du catalogue,
placés dans le repère de la pièce. Le plan se calcule sans rien poser (fonction pure, testée),
puis `PlaceKit` le pose. Un kit n'ajoute que du décor : ni murs, ni lumière, ni mécanisme. Il se
pose **en plus** de ce que le lieu contient déjà.

**Repère (`KitFrame`)**

| Champ | Rôle |
|---|---|
| `origin` | milieu du mur du fond, au sol (position globale, m) |
| `into` | direction du mur du fond vers la salle |
| `right` | direction latérale des `v` positifs |
| `onFloor`, `floorY` | `onFloor` vrai : pose sur un plancher d'altitude absolue `floorY` (étage, socle de ville-tour) ; faux : pose sur le terrain |

Chaque objet (`KitItem`) donne : son identifiant de catalogue, `u` (distance au mur du fond, m),
`v` (écart latéral, m), `faceDeg` (direction regardée par l'avant de l'objet : 0 = vers la
salle, 90 = vers `right`) et son échelle.

**Kits disponibles**

| Fonction | Emprise | Contenu |
|---|---|---|
| `GeoleCellKit(largeur, profondeur, occupation)` | cellule de 3,6 m au moins dans chaque sens ; la bande du fond (1,3 m) reste libre pour un banc ou des anneaux | `bat_flanc` le long du mur de gauche, `litiere_paille` (échelle 0,7) et `seau_geole` à droite, plus l'occupation |
| `QuestionPostKit()` | 7 m le long d'un mur × 4 m devant lui | `vierge_fer`, `table_question` et `brasero_bourreau` contre le mur, `chevalet` devant (1 m de passage) |

Occupations d'une cellule (`CellMood`) :

| Valeur | Ajoute |
|---|---|
| `Occupied` | rien (cellule simple) |
| `Shackled` | `bloc_attache` et `boulet_forcat` |
| `Forgotten` | `squelette_gisant` couché sur la paille |
| `Chained` | `squelette_enchaine` face à la grille |

**Exemple** (prison d'une ville-tour, `Settlements.cpp`) :

```cpp
namespace tb = tools::world_gen::toolbox;
tb::KitFrame frame;
frame.origin = milieuDuMurDuFond; frame.into = versLaGrille; frame.right = lateral;
frame.onFloor = true; frame.floorY = socleY;
const std::vector<tb::KitItem> cell = tb::GeoleCellKit(4.0, 4.0, tb::CellMood::Chained);
tb::PlaceKit(w, frame, cell, "magistrya_geole_3");
```

| `CryptKit()` | 6 m le long d'un mur × 3,5 m | `sarcophage` le long du mur, `cercueil`, `tas_cranes`, `bougies_sol`, `crane_bougeoir`, `ossements` |
| `LaboratoryKit(largeur, profondeur)` | pièce de 12 × 10 m au moins ; le centre (4 × 5 m) reste libre pour une table | `athanor`, `soufflet`, `cuve_specimen` au fond ; `creuset`, `mortier`, `sechoir_herbes` le long des murs ; `table_alchimie`, `lutrin_grimoire`, `caisse_reactifs` |
| `TempleKit(avecIdole)` | 9 m de large × 8 m | `idole_pierre` (ou place laissée à un autel existant), `brasero_froid`, `banniere_rite`, `coupe_offrandes`, `encensoir`, `cercle_rituel`, `bougies_sol` |
| `CaveKit(variante, hauteurDeVoute)` | 8 m le long d'une paroi × 4 m | variante 0 : champignons et rocher ; 1 : colonne brisée et vasque ; 2 : stalagmites et nid. Avec une voûte : `rideau_stalactites`, `stalactite`, `racines_pendantes` suspendus |
| `BarracksKit(avecLits)` | 10 m de large × 7 m | `ratelier_armes`, `pile_boucliers`, `faisceau_lances`, deux `etendard`, `table_guerre`, `baril_fleches`, deux `cible_tir` ; quatre `lit_paillasse` en option |

Un objet de kit peut être posé au sol (défaut), au mur (`KitMount::Wall`, `heightM` = hauteur
de son bas) ou à la voûte (`KitMount::Ceiling`, `heightM` = hauteur de la voûte).

**Où les voir en jeu**

| Kit | Lieu |
|---|---|
| Geôle | prison de Magistrya (détail ci-dessous) |
| Laboratoire | laboratoire du palais de Magistrya, derrière la salle du trône : en plus de la table de pierre et des étagères |
| Grotte | couloirs de la salle des Échos (donjon de l'Oracle) : un coin de grotte face à chaque éclat de cristal, stalactites sous la voûte |
| Crypte | fond secret du Puits des Questions (salle des Échos), côté ouest |
| Caserne | quartier des légions de la Lune (camps complets, pas les avant-postes) : adossé à la palissade nord |
| Temple | obélisques de prière de la Lune : autour de la pierre levée |

Prison de Magistrya (socle de la ville-tour, porte à l'enseigne de la
prison). Cinq cellules meublées (occupations : simple, fers, oubliée, enchaînée, simple), poste
de question contre le mur de gauche en entrant, carcan et poteau dans la moitié droite, tas de
crânes dans le coin du fond.

**Ajouter un kit** : une fonction qui renvoie un `std::vector<KitItem>` (commentaire `///` :
emprise à garder libre), un cas dans `TestBoiteAOutils`, une ligne au tableau ci-dessus.

`PlaceOnFloor(w, "identifiant", p, floorY, lacet)` pose un seul outil du catalogue sur un
plancher (même règle que `Place`, altitude absolue).

## 10. Faire évoluer la boîte

**Ajouter un objet au catalogue**

1. Le mesh existe dans `game/data/meshes/props/` avec ses LOD (registre
   `tools/asset_pipeline/decor/decor_specs.json`, contrôle `validate_decor.py`).
2. Ajouter une ligne à `kCatalog` (`Toolbox.cpp`), en fin de sa famille. L'identifiant
   est en français, minuscules, sans accent, et ne change plus jamais.
3. Ajouter la ligne correspondante au tableau du §4 (identifiant entre accents graves).
4. Si l'objet est une pièce de bâtiment (`kPiece`), décrire sa collision dans
   `building_pieces.json`.

Les tests refusent un identifiant en double, un mesh absent, une pièce sans collision
ou un outil absent de ce document.

**Fiches de décor du lore** : `tools/lore/sync_decors.py` marque un décor « posé par le
générateur » quand le source d'un lieu cite son mesh, le pose par son identifiant de catalogue
(`Place(w, "identifiant", …)`) ou appelle un outil composé qui le pose (table `TOOL_MESHES` du
script, à compléter avec tout nouvel outil composé). Le catalogue seul (`Toolbox.cpp`) ne compte
pas : nommer un mesh n'est pas le poser.

**Ajouter un outil composé** : une fonction dans `Toolbox.h` (commentaire `///` : rôle,
paramètres avec unités, effet de bord), construite sur les primitives ; un cas dans
`TestBoiteAOutils` ; un exemple au §2.

**Ajouter une primitive qui écrit un nouveau champ** : définition dans
`WorldGenContext.h`, écriture dans `Output.cpp` (clé additive, commentée), lecture côté
client ou shard, test, puis §1 et §5 de ce document.

## 11. Objets mobiles (chariot, reliquaire)

Un décor est cuit à sa place une fois pour toutes. Un objet qui **se déplace** dans le monde (le chariot qui suit
le pèlerin, le reliquaire qu'on pose et qu'on reprend) est une entité du shard, comme une créature, que le client
dessine avec un objet au lieu d'un personnage. Livré le 10/12/2026 (décision Q8 b du 09/12/2026).

| Étape | Quoi |
|---|---|
| 1. Objet | une ligne dans `ENTITY_PROPS` de `tools/asset_pipeline/entity_props/build_entity_props.py` : identifiant (a-z, 0-9, `_`) → décor **existant** de `game/data/meshes/props/` |
| 2. Fabrication | `python tools/asset_pipeline/entity_props/build_entity_props.py` écrit `game/data/models/props/entities/<id>/<id>.glb` (la géométrie du décor liée à un os unique) et `<id>.materials.json` (textures de chaque matériau, sphère englobante). Ni Blender ni géométrie nouvelle ; sortie identique d'une exécution à l'autre |
| 3. Archétype | `game/data/creatures/archetypes.json` : `"model": { "mesh": "humains", "prop": "<id>", "scale": 1.0 }`, comportement d'ambiance, non attaquable. `mesh` reste exigé (repli d'un client plus ancien) |
| 4. Emploi | le shard pose l'entité comme une créature : chariot d'une escorte (`wagon_archetype`, `PlaceEscortRoute`), objet d'une opération (`object.archetype`, [`OPERATIONS.md`](OPERATIONS.md)) |

| Objet | Décor d'origine | Archétype | Emploi |
|---|---|---|---|
| `chariot` | `Prop_Wagon_Loaded` | 183 Chariot du pèlerin | suit le pèlerin de l'épreuve d'escorte, à 4,5 m |
| `reliquaire` | `Relic_Casket_1` | 184 Reliquaire des épreuves | objet unique de l'opération « Le reliquaire disputé » |

Côté client : `src/client/world/EntityPropCatalog.{h,cpp}` (identifiant, fichier voisin), `Engine::LoadEntityProp`
et `Engine::RecordEntityProps` (`src/client/app/Engine.cpp`, même chemin de rendu que le bateau des lignes
maritimes). L'objet est posé sur le sol du client, tourné selon le cap de l'entité ; au plus 8 objets mobiles
dessinés à la fois, jusqu'à `client.entity_props.render_distance_m` (400 m par défaut).

Contrôles : `entity_prop_catalog_tests` (chaque archétype `model.prop` a son objet, chargé par le vrai chargeur
du client ; chaque matériau a ses textures) ; workflow `decor-assets` (`build_entity_props.py --check` : l'objet
suit son décor d'origine).

Limites : pas de collision (on traverse l'objet), pas de roues qui tournent ni d'attelage, pas de niveaux de
détail (objets rares et proches), ombre portée non vérifiée. Jamais affiché en jeu à ce jour.

## 12. Suite prévue

| Lot | Contenu |
|---|---|
| Interactions | livrées : sièges (§7), lits (§7), murs invisibles vérifiés par le shard et affichage `/murs` (§5) |
| Objets à deux états (suite) | livrés (§8). À venir : animation entre les deux poses, son d'ouverture, porte secrète pivotante, dalle de pression, objet destructible, collision des herses vérifiée par le shard |
| Assets (décors de donjon) | lots 1 à 9 livrés (§4, §8). À venir : reprise des meubles jugés insuffisants |
| Décalques (reporté) | taches de sang, griffures, impacts, flaques, poussière |
| Kits d'ambiance | livrés (§9) : geôle, crypte, laboratoire, temple, grotte, caserne |
| Mise en place | faite pour les six kits (§9). À venir : pose des objets muraux et suspendus dans les lieux bâtis existants |

### Anciens systèmes en doublon (décision du propriétaire, 07/12/2026)

| Système | État au 10/12/2026 |
|---|---|
| « Dungeon Portal » (M100.43) : entrée de donjon par le master | **partie serveur retirée** : handler du master (`EnterDungeonHandler`), payloads (`DungeonPayloads`), opcodes 197/198 (valeurs réservées). Remplacé par les passages et cartes instanciées du shard |
| « Dungeon Portal » : outil de l'éditeur, fichier `dungeon_portals.bin` | **conservé** (outil d'édition seul, non lu par le jeu). Le retirer touche une quarantaine de fichiers de l'éditeur (outil, panneaux, scène, préréglages de zone, tests) : chantier à part |
| Objets interactifs M100.32 : panneau de l'éditeur (`InteractivePanel`) | **retiré** (jamais instancié) |
| Objets interactifs M100.32 : format `interactives.bin`, simulateur, tests | **conservés** : le format est écrit par l'export de l'éditeur et couvert par ses tests d'aller-retour |
| Table SQL `dungeon_instances` (migration 0063) | **conservée**, plus écrite par personne (aucune migration destructive) |
