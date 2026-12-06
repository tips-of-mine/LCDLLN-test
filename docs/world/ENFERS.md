# Les Enfers — seconde carte jouable

« Les Enfers » est une **vraie seconde carte**, séparée du continent des Royaumes
(`docs/world/ROYAUMES.md`) : son propre repère global, ses propres cellules, sa
propre grille d'intérêt. Ce n'est pas un groupe de cellules réservées dans la
grille du continent.

> **Voir aussi** : index [`README.md`](README.md) ; synthèse de la carte au v1.0.108 :
> [§7](#7-synthèse-de-la-carte-des-enfers-v10108) ; continent : [`ROYAUMES.md`](ROYAUMES.md) ;
> sources BD et décisions : [`LORE_BD.md`](LORE_BD.md) §15.8, §16.10, §16.12 ; évolutions de la
> branche : [`CHANGELOG_CARTE_v1.0.72-v1.0.108.md`](CHANGELOG_CARTE_v1.0.72-v1.0.108.md).

## 1. La carte

| Point | Valeur |
|---|---|
| Source | `game/data/world/enfers/world_master.json` (`world_id` `enfers`) |
| Cellules | **9 cellules** de 10 km en carré 3 × 3 (v1.0.71) : la croix `N000_E000` (centre), `N001_E000`, `N000_E001`, `S001_E000`, `N000_W001` et les 4 coins `N001_W001`, `N001_E001`, `S001_W001`, `S001_E001` |
| Biome | croix `V` (volcanic_area) ; coins `M` (mountain_range), générés ; couronne extérieure `M` (N002/S002, W002/E002) non générée (mur invisible) dans la grille 5 × 5 |
| Niveaux | zone de départ de la Légion infernale, **niveau 1 à 10** ; seuls les boss et les abords des portails peuvent être plus élevés |
| Dossiers | `zones/enfers_nXXX_eYYY/`, `instances/zone_enfers_*/`, `world/enfers/` |
| Identifiants | zone ids `2 000 000 + (n+500)·1000 + (e+500)` ; carte `kEnfersMapId` = 999 998 |
| Code | `src/shared/world/WorldCells.h` : `CellMap::Enfers`, `CellDirName(c, map)`, `CellZoneId(c, map)`, `CellMapOfZoneId`, `MapCell` |

La carte d'un joueur se déduit de sa **zone** (`character_progress.zone_id`) et
jamais de sa position (les deux repères se recouvrent : (0, 0) existe sur les
deux cartes). Aucune migration de base : un nouveau personnage sans zone est
sur la carte du départ de sa race.

### Région de départ (v1.0.71)

**Décisions du propriétaire (09/11/2026)** : les 4 coins sont ouverts (région de départ 3 × 3 de la
Légion = les 9 cellules) ; les Enfers sont une zone de niveau 1 à 10 (boss et abords des portails
exceptés) ; pas de hameau, la Citadelle reste la seule ville. Les coins gardent le code `M` :
`tools/world_gen` génère les cellules `M` comme sur le continent (S008_E009 à S008_E011) ; pentes
médianes ≈ 20° contre ≈ 15° sur la croix, 91 % du sol sous 35°. Leurs mines procédurales sont tenues
par la Légion (race `demons`, `Places.cpp`), pas par des nains. POI `[GD]` (genres existants) :

| Case | Biome | POI |
|---|---|---|
| N001_W001 | `M` | Ruines du Bastion des Damnés (`ruine`) |
| N001_E001 | `M` | Camp d'épreuve des Recrues (`camp`) |
| S001_W001 | `M` | Autel des Pactes (`sanctuaire`) |
| S001_E001 | `M` | Faille des Cohortes (`faille`) |
| S001_E000 | `V` | Poste de garde du Portail I (`camp`), à 400 m à l'est du portail |

**v1.0.81** (lieux des tomes 15-22, §6) : 7 POI de haut niveau sur les bras de la croix, placés par décalage
(`offset_x_m` / `offset_z_m`) loin des portails ; la case de la Citadelle n'en reçoit aucun.

| Case | POI (genre, décalage depuis le centre) |
|---|---|
| N001_E000 | Palais de Lucifer (`temple`, 0 / −3 250 m), Nef des Âmes (`salle`, −2 000 / −3 250 m), Plateau du Rituel (`sanctuaire`, +2 750 / −2 250 m) |
| N000_W001 | Mer de lave (`volcan`, −2 750 / −1 250 m), Seuil des Plans (`faille`, −2 750 / +2 250 m) |
| N000_E001 | Canyon des Falaises rouges (`defile`, +2 500 / −2 000 m, viaduc compris), Plateaux suspendus des Légions (`camp`, +2 500 / +2 500 m) |

**Palette (v1.0.83)** : le générateur applique aux Enfers une palette infernale (T15-22) : ni herbe, ni forêt,
ni broussaille, ni neige ; sol de terre rouge-brun et de roche (splat), arbres morts et rochers ; sur la carte du
monde, roche rouge striée, basalte noir, cendre grise et lave jaune-orange (mer de lave autour de la Mer de lave de
N000_W001, fleuves de lave dans la croix). **Depuis la v1.0.123** la lave est lumineuse en jeu et tue en 3 s (LORE_BD §16.49).
Détail : [`LORE_BD.md`](LORE_BD.md) §16.12.

Aucune route : une seule ville, donc rien à relier pour le générateur, et le réseau routier du lore
(`routes`) ne couvre pas les Enfers. Faune procédurale de la carte (`Population.cpp`, `CreatureFor`) :
diablotins errants (150) près de la Citadelle, chiens des cendres (151) ensuite, ogres (161, niveau 10)
au plus loin ; aucun élémentaire de braise (164, niveau 12). Lore et faune : [`LORE_BD.md`](LORE_BD.md) §15.8.

## 2. La Citadelle de la Légion

Au centre (`citadelle_legion`, kind `camp`, race `demons`, `start_for` `["legion"]` : faction de jeu
« Légion infernale », v1.0.61, lore `faction_legion_infernale`) :

- les **démons naissent ici** (faction `legion`, repli race `demons` ; `world/enfers/start_locations.json`, fusionné par
  `StartLocationTable::LoadForWorld` côté master et shard) ;
- **Maltheus** (`demon_heraut`) et **Ysviel** (`demon_ysviel`) y ont été déplacés
  depuis l'ancien camp de Tsaroth (retiré du continent) ;
- un **cimetière neutre** (faction `-`, toutes factions) est généré au centre
  (respawn : `SameMap`, seuls les joueurs des Enfers l'utilisent).

## 3. Les portails

Vue d'ensemble de tous les moyens de changer de lieu (portails, passages, portes d'instance, arche de la Tour
Carrée vers la Lune depuis la v1.0.149) : [`PORTAILS.md`](PORTAILS.md).

Les 5 Portes des enfers du continent (`poi_porte_1..5`) sont reliées une à une
aux 5 portails des Enfers (champ `link` des POI, `"<monde>:<id>"`) :

| Continent | Cellule | Enfers | Cellule |
|---|---|---|---|
| Porte des enfers I | `S013_E000` | Portail I | `S001_E000` |
| Porte des enfers II | `N008_E007` | Portail II | `N001_E000` |
| Porte des enfers III | `S005_W011` | Portail III | `N000_W001` |
| Porte des enfers IV | `S005_E011` | Portail IV | `N000_E001` |
| Porte des enfers V | `N008_W007` | Portail V | `N000_E000` |

Le générateur écrit `world/<monde>/portals.json` (position globale, altitude du
sol, `radius_m` 6, `arrival_offset_m` 8). Le shard (`src/shardd/world/PortalNetwork`) :

- **toutes les races** passent, **dans les deux sens**, par n'importe quelle porte ;
- un joueur **mort** ne passe pas ;
- déclenchement dans le rayon (6 m) ; arrivée à 8 m au sud du portail apparié,
  hors de son rayon ;
- **réarmement** après 5 s passées hors de tout rayon (aussi à la connexion) ;
- passage = `ServerApp::TransferToMap` : sauvegarde, `ZoneChange` (canal fiable)
  puis `ForcePosition` (nouvelle époque de mouvement, hauteur reprise du client),
  anti-triche remis à zéro. Les MJ changent aussi de carte par `/tp <lieu>`
  (lieux des Enfers dans l'annuaire), `/goto`, `/summon`, `/back`.

Côté client (`EngineCells.cpp`), une seule carte est résidente : à l'annonce
d'une autre carte (`FollowServerCellMap`), `SwitchCellMap` vide tuiles,
heightmaps, eau, PNJ statiques et relit cellules, eau, POI de quêtes et carte du
monde de la nouvelle carte, puis charge synchronement l'arrivée (comme un
téléport : pas d'écran de chargement dédié). La carte à découvrir ne couvre que
le continent ; la carte des Enfers est entièrement visible.

## 4. Hostilité de la Légion envers les humains

Les PNJ démons de la Citadelle (archétypes 240 citoyen, 241 légionnaire,
242 marchand) portent dans `creatures/archetypes.json` :

```json
"behavior": { "kind": "ambient", "hostileToRaces": ["humains"], "aggroRadius": 18.0 }
```

- Shard (`ServerApp::EngageHostileRaces`) : un PNJ d'ambiance hostile quitte sa
  routine dès qu'un joueur vivant d'une race listée entre dans `aggroRadius` m,
  combat avec l'IA des créatures (poursuite, laisse du spawner), puis regagne son
  poste et reprend sa routine.
- Ces joueurs peuvent **riposter** (`CanBeAttackedByRace`) ; les autres races ne
  peuvent toujours pas frapper ces PNJ.
- Client : pour un joueur de ces races, le PNJ a une plaque d'ennemi et se cible
  au Tab.

La liste est configurable par archétype (toute race, tout PNJ d'ambiance).

## 5. Générer

```powershell
.\lcdlln_world_gen.exe --content game/data --world enfers
```

~2 min (9 cellules). La CI génère `royaumes` puis `enfers` avant l'empaquetage
et vérifie `world/enfers/start_locations.json` et les deux `portals.json`.
Déploiement : client, master et shard **en lock-step** (`kProtocolVersion` 20).

## 6. Lieux et hiérarchie des tomes 15-22 (v1.0.81)

**Décisions du propriétaire (11/11/2026)** : à l'époque du jeu (entre le T1 et le T11), **Lucifer** est le maître
des Enfers ; les tomes 16 à 22, où il a disparu et où Belzébuth règne, sont postérieurs et ne s'appliquent pas. Les
tomes 15 à 22 sont une référence visuelle et technique, sauf les Enfers et les dragons de Xygga, intégrés au lore.
Détail et sources : [`LORE_BD.md`](LORE_BD.md) §16.10.

**Hiérarchie** (`regle_hierarchie_enfers`) : Lucifer (nom secret lu « Nerheneïm », T15 p.31) ; princes : Belzébuth,
Roi des Mouches (grand prince, non jouable, utilisable dans les histoires), Pazuzu (cieux des Enfers), Proserpine et
Helle (archidémonesses), Quetebah, Bellatrux, maîtres des plans ; en dessous : la mère de Wismerhill, la démone
conseillère de Belzébuth, les ducs des abysses, les démons de cour, la garde rouge, Sorrow, Bourzigutt ; puis les
légions. Les démons restent hostiles aux humains (§4).

**Sur la carte** (§1, v1.0.81) : le palais de Lucifer (nef gothique rouge, piliers de crânes, sol vert au
pentagramme, Grand Trône doré sur une pyramide de visages hurlants, bain de sang aux défenses d'ivoire), la nef des
âmes et le plateau du rituel au nord ; la mer de lave et le Seuil des Plans à l'ouest ; le canyon des falaises
rouges (fleuves et cascades de lave, viaduc aux gueules qui vomissent la lave, pyramides inversées flottantes) et les
plateaux suspendus des légions à l'est. Le pentacle étoilé de seuil est rattaché aux 5 portes (lore, sans POI).
Contenu de haut niveau (55-70, palais 66-70) dans la zone de départ 1-10, permis si les chemins sont balisés.

**Hors carte** (`regle_plans_infernaux`) : les plans du Jardin des Supplices, des eaux sombres, du feu, de la
maladie, des insectes et le plan prison s'atteignent par le **Seuil des Plans** (N000_W001). Ce n'est pas un
portail apparié : aucun transfert de carte n'existe encore (instances à créer).

**Ce qui est réel en jeu** : les 7 POI (repère, nom, aplanissement de 40 m), générés avec les 9 cellules sans
avertissement. **Lore seulement** : pas de lave, de palais, de viaduc ni de plateau suspendu modélisés ; pas de PNJ ni
de boss pour Lucifer et les princes ; plans sans instance.

## 7. Synthèse de la carte des Enfers (v1.0.108)

Vue d'ensemble pour un contributeur : ce qui fait foi, où sont les données, ce qui existe en jeu.

### 7.1 Hiérarchie (`regle_hierarchie_enfers`, v1.0.81)

À l'époque du jeu (T1-T11), **Lucifer** règne ; les tomes 16-22 (Belzébuth régent puis maître)
sont postérieurs et ne s'appliquent pas. Pas de noms inventés : désignations descriptives.

| Rang | Personnages (fiches `persons`, faction `faction_legion_infernale`) | Note |
|---|---|---|
| Maître | Lucifer (`char_lucifer_prince_tenebres`), nom secret « Nerheneïm » (T15 p.31) | trône au Palais de Lucifer |
| Princes | Belzébuth, Roi des Mouches (`char_belzebuth`, grand prince **non jouable**, utilisable dans les histoires) ; Pazuzu (cieux des Enfers) ; Proserpine et Helle (archidémonesses) ; Quetebah ; Bellatrux | |
| Maîtres des plans | Fleur du Mal (Jardin des Supplices) ; prince-pieuvre violet, démon de flammes à tête de crâne, prince vert pustuleux, prince insectoïde violet (`char_maitre_plan_*`) | un par plan hors carte |
| En dessous | mère de Wismerhill ; démone conseillère de Belzébuth ; ducs des abysses ; démons de cour ; garde du palais (« garde rouge ») ; Sorrow (six bras) ; Bourzigutt | |
| Puis | les légions (Légion infernale, faction de jeu `legion`) | départ des démons à la Citadelle |
| Hors hiérarchie | l'archimage Crâne (`char_archimage_crane`), archimage de Methraton | pas un démon |

### 7.2 Lieux de la carte

| Case | Biome | Lieux (POI, genre) | Niveaux (zone 1-10) |
|---|---|---|---|
| N000_E000 | `V` | **Citadelle de la Légion** (ville de départ, cimetière neutre ; fiche du lore `citadelle_legion` depuis la v1.0.128), Portail V ; pentacle étoilé de seuil (lore, sans POI) | 1-10 |
| N001_E000 | `V` | Portail II ; Palais de Lucifer (`temple`), Nef des Âmes (`salle`), Plateau du Rituel (`sanctuaire`) | POI de haut niveau (palais 66-70) |
| N000_W001 | `V` | Portail III ; Mer de lave (`volcan`), Seuil des Plans (`faille`) | POI de haut niveau (55-70) |
| N000_E001 | `V` | Portail IV ; Canyon des Falaises rouges et Viaduc des Gueules de lave (`defile`), Plateaux suspendus des Légions (`camp`) | POI de haut niveau (55-70) |
| S001_E000 | `V` | Portail I ; Poste de garde du Portail I (`camp`) | 1-10 (abords du portail plus forts) |
| N001_W001 | `M` | Ruines du Bastion des Damnés (`ruine`) | 1-10 |
| N001_E001 | `M` | Camp d'épreuve des Recrues (`camp`) | 1-10 |
| S001_W001 | `M` | Autel des Pactes (`sanctuaire`) | 1-10 |
| S001_E001 | `M` | Faille des Cohortes (`faille`) | 1-10 |

Décalages exacts des POI : [§1](#1-la-carte). Le contenu de haut niveau dans la zone 1-10 est
admis s'il est balisé (décision v1.0.78). Portails appariés aux Portes du continent : [§3](#3-les-portails).

### 7.3 Plans hors carte (`regle_plans_infernaux`)

Jardin des Supplices, plan des eaux sombres, plan du feu, plan de la maladie, plan des insectes,
plan prison. Accès prévu par le **Seuil des Plans** (N000_W001) ; ce n'est pas un portail apparié :
**aucune instance ni aucun transfert de carte n'existe encore**.

### 7.4 Palette du générateur (v1.0.83)

| Sortie de `tools/world_gen` (carte `enfers`) | Rendu |
|---|---|
| Splat `terrain_splat.slap` | terre rouge-brun (plaines, chemins) et roche (pentes, coins `M`, sommets) ; canal A (neige) = **lave** depuis v1.0.123 (rendue lumineuse : `zone.json` `render.terrain.lava_layer`) ; pas d'herbe |
| Masque de lave `lava_mask.lvmk` (v1.0.123) | canal A du splat en blocs de ≈ 20 m (512², moyenne) et altitude la plus haute du sol du bloc ; lu par le serveur (mort en 3 s) ; seulement les cellules avec de la lave |
| Masque d'herbe, densité forestière | vides |
| Décor `scatter.bin` | arbres morts (calcinés) et rochers seulement |
| Carte du monde `world_map.png` | roche rouge striée par l'altitude, basalte noir, cendre grise au sommet, lave jaune-orange non ombrée |
| Lave (`InfernalLavaAt`) | mer de lave (~1,7 km) autour de la Mer de lave, fleuves de lave (80-120 m) dans la croix, tenus à l'écart des villes et des lieux |

Toutes les branches sont gardées par `IsInfernalMap` : le continent n'est pas touché.

### 7.5 Réel en jeu / lore seulement

| Réel en jeu | Lore seulement (à faire) |
|---|---|
| 9 cellules, Citadelle, cimetière neutre, 5 portails appariés, lave lumineuse et mortelle (3 s, v1.0.123), POI (repère, nom, aplanissement), palette, faune procédurale, hostilité des démons envers les humains | palais / viaduc / plateaux modélisés, PNJ et boss (Lucifer, princes), instances des plans, carte des Enfers dans l'éditeur de lore |
