# Portails et passages — comment un joueur change de lieu

Lore v1.0.149 (atelier du propriétaire du 06/12/2026, LORE_BD §16.75). Ce document décrit **tous** les moyens de
déplacer un joueur d'un point à un autre en dehors de la marche : il fait foi pour le code, les données et la carte.

## 1. Les cartes du monde

Le monde est fait de **quatre cartes** découpées en cellules de 10 km (`src/shared/world/WorldCells.h`). Chaque
carte a son propre repère : un même point (x, z) sur deux cartes désigne deux lieux différents.

| Carte (`world_id`) | Rôle | Cellules | Zone ids | Master |
|---|---|---|---|---|
| `royaumes` | continent | 42 × 46 (grille du lore) | 1 000 000+ | `game/data/world/royaumes/world_master.json` |
| `enfers` | départ de la Légion infernale (démons) | 3 × 3 | 2 000 000+ | `game/data/world/enfers/world_master.json` ([ENFERS.md](ENFERS.md)) |
| `interieurs` | cartes de quête et de raid **instanciées** (une case par carte) | 1 × 100 | 3 000 000+ (modèle) ; 10 000 001+ (exemplaire) | `game/data/world/interieurs/world_master.json` |
| `lune` | base de la Lune Noire, départ de sa faction | 3 × 3 | 4 000 000+ | `game/data/world/lune/world_master.json` |

Le client ne garde qu'**une** carte chargée à la fois (`Engine::SwitchCellMap`) : changer de carte vide les
cellules de l'ancienne et charge l'arrivée, sous un **fondu** de ≈ 1,2 s (décision 8b, toutes les cartes).

## 2. Les quatre mécanismes

| # | Mécanisme | Données (générées par `tools/world_gen`) | Code (shard) | Change de carte ? |
|---|---|---|---|---|
| M1 | **Portail entre cartes** | `world/<monde>/portals.json` | `src/shardd/world/PortalNetwork` → `ServerApp::TransferToMap` | oui |
| M2 | **Passage dans une même carte** (porte à condition) | `world/<monde>/passages.json` | `src/shardd/world/DoorPassages` | non (téléport) |
| M3 | **Porte d'instance** (vers l'exemplaire d'un groupe) | `passages.json` (`to_instance`, `instance_exit`), `world/instances/instance_templates.json`, `world/<monde>/instance_entries.json` | `DoorPassages` + `InstanceDirectory` (`ServerAppInstances.cpp`) | oui (Intérieurs) |
| M4 | **Téléport MJ** | annuaire des lieux (`places.json`, `secret_places.json`) | `/tp`, `/goto`, `/summon`, `/back` | selon la cible |

Règles communes aux portails et aux passages :

- déclenchement quand le joueur **vivant** entre dans le rayon ; un joueur mort ne passe pas ;
- l'arrivée est **hors du rayon** du portail ou du passage d'en face ;
- **réarmement** : il faut rester 5 s hors de tout rayon avant un nouveau passage (pas d'aller-retour en boucle,
  ni de passage immédiat après une connexion ou un téléport MJ) ;
- un refus est signalé **une seule fois** par entrée dans le rayon (message système) ;
- l'accès dépend de la quête et de ses conditions, **jamais du nombre de joueurs** (règle du 05/12/2026) ;
- le transfert repart d'une nouvelle époque de mouvement (`ForcePosition`) et remet l'anti-triche à zéro.

### Repère visuel : le vortex

Chaque entrée porte un **vortex** (disque tournant, `src/client/render/VortexPass`, données `world.vortices` du
`zone.json` de la cellule) : **bleu** pour une quête, **violet** pour un raid, **vert** pour l'arche Tour Carrée ↔
Lune (flammes de l'arche, BD-A5 p.12 ; décision 7a : les Portes des enfers n'en ont pas). Il brille quand le
joueur remplit les conditions, il est terne sinon.

Règles d'affichage arrêtées le 09/12/2026 (retours du propriétaire sur captures en jeu) :

| Règle | Détail |
|---|---|
| Un vortex marque une quête, un raid ou un voyage | un lieu de la carte du monde qui n'est ni l'un ni l'autre n'en porte pas : sa porte est simplement ouverte (grande porte SO de l'Oracle) |
| Pas de cercle au sol | seul le disque est dessiné (`VortexPass`, mode 0) |
| Dans le plan de la porte | le vortex se pose sur la porte, le déclencheur du passage reste devant et le couvre (`kDoorVortexS` de `Oracle.cpp`) |
| Un portail affiché est utilisable | un vortex dont le passage dépend d'un objet à deux états porte `requires_mechanism` : le client ne le dessine qu'une fois cet objet ouvert (`PlaceVortex(..., requiresMechanism)`) |
| Conditions lunaires (12/12/2026) | un passage `lunar_phases` (phases 0..7 du cycle des portes, voir `QUETES.md` §2) ne s'ouvre que pendant ces phases ; le shard refuse sinon avec « La porte reste close : elle ne s'ouvre qu'à la pleine lune. ». Son vortex porte les mêmes phases (`VortexDef::lunarPhases`) et reste terne hors de ces phases |

## 3. Les portails entre cartes (M1)

Un POI du master porte un `link` `"<monde>:<id>"` vers son portail apparié. Champs facultatifs depuis la v1.0.149 :

| Champ du master | Rôle | Défaut |
|---|---|---|
| `portal_radius_m` | rayon de déclenchement (1 à 12 m) | 6 |
| `free_factions` | factions de jeu qui passent toujours | aucune |
| `requires_quests` | quêtes exigées des autres (acceptées, prêtes à rendre ou terminées) | aucune |
| `denied_message` | message en cas de refus | aucun |

Sans `free_factions` ni `requires_quests`, le portail est ouvert à tous. Avec `free_factions` seul, il est réservé
à ces factions. Le générateur ajoute l'arrivée explicite (`arrival_x`, `arrival_z`) quand la forme bâtie l'impose
(intérieur de la Tour Carrée) ; sinon l'arrivée est décalée de 8 m au sud du portail apparié.

### 3.1 Royaumes ↔ Enfers : les 5 Portes des enfers

Ouvertes à **toutes les races, dans les deux sens** ; un démon sort et rentre par la porte de son choix.

| Continent | Cellule | Enfers | Cellule |
|---|---|---|---|
| Porte des enfers I (`poi_porte_1`) | `S013_E000` | Portail I (`poi_enfers_porte_1`) | `S001_E000` |
| Porte des enfers II (`poi_porte_2`) | `N008_E007` | Portail II (`poi_enfers_porte_2`) | `N001_E000` |
| Porte des enfers III (`poi_porte_3`) | `S005_W011` | Portail III (`poi_enfers_porte_3`) | `N000_W001` |
| Porte des enfers IV (`poi_porte_4`) | `S005_E011` | Portail IV (`poi_enfers_porte_4`) | `N000_E001` |
| Porte des enfers V (`poi_porte_5`) | `N008_W007` | Portail V (`poi_enfers_porte_5`) | `N000_E000` (Citadelle) |

Rayon 6 m, arrivée 8 m au sud. Le Seuil des Plans (Enfers `N000_W001`) n'est **pas** un portail : les plans
infernaux restent à créer (instances).

### 3.2 Royaumes ↔ Lune : l'arche de la Tour Carrée (v1.0.149)

| Extrémité | POI | Cellule | Rayon | Conditions | Arrivée |
|---|---|---|---|---|---|
| Royaumes : arche au cœur de la **Tour Carrée** (rez-de-chaussée, face à la porte) | `poi_arche` (`tour`) | `S004_E020` | 2,5 m | Lune Noire libre ; sinon quête `lune_incursion` | depuis la Lune : dans la tour, entre l'arche et la porte |
| Lune : **Arche de la Terrasse des Vers** | `poi_lune_arche` (`portail`) | `N000_E000` | 2,5 m | aucune (on repart toujours) | depuis la Tour : devant l'arche, côté palais |

- La faction `lune_noire` naît sur la Lune (Palais de la Lune Noire) et franchit l'arche librement.
- Les autres factions obtiennent le passage par la quête **« L'incursion de la Lune »** (Orveth, à Dhuzvelt) ; sur
  la Lune, la garde lunaire (`hostileExceptFactions: ["lune_noire"]`) les attaque à vue (décision 11b).
- La tour garde ses 24 étages (≈ 75 m) ; l'arche (≈ 3,5 × 5,3 m) occupe le centre de la salle de 10 m (12a).

## 4. Passages et portes d'instance (M2, M3)

| Porte | Carte | Vers | Conditions | Type |
|---|---|---|---|---|
| Grande porte SO de l'Oracle | Royaumes `N000_E000` | salle de l'Oracle (même carte) | aucune | porte ouverte, franchie à pied (09/12/2026 : plus de passage ni de vortex) |
| Porte de l'est de l'Oracle | Royaumes `N000_E000` | **salle des Échos**, exemplaire du groupe (Intérieurs `N000_E000`) | `oracle_appel`, `oracle_echos` | M3 |
| Sorties de la salle des Échos (Seuil et arène) | Intérieurs | devant la porte de l'est | aucune | M3 |
| Raccourci Seuil ↔ Antichambre de la salle des Échos | Intérieurs | même exemplaire | levier du raccourci abaissé (`requires_mechanism`) | M2 |
| Trappe de la rampe du Puits des Questions | Intérieurs | fond du Puits (même exemplaire) ; remontée libre | trappe ouverte (`requires_mechanism`) | M2 |

Exemplaire d'instance : un par groupe (joueur seul : le sien), démarré au premier joueur, renvoi devant la porte
15 s après le succès ou l'échec, détruit après 10 min vide ; retour dans l'exemplaire à la reconnexion s'il existe
encore. Avec un shard d'instances (`server.role = instances`), le master relaie le transfert (messages 218 à 220).

## 5. Ajouter un portail ou un passage

1. Portail entre cartes : deux POI (un par master) dont les `link` se répondent ; rayon et conditions dans le master
   de la carte de départ ; relancer `lcdlln_world_gen` sur les deux cartes. La CI vérifie le nombre de portails de
   chaque carte (`build-linux.yml`).
2. Passage d'une même carte ou porte d'instance : posé par la mise en page du lieu dans `tools/world_gen` (ex.
   `Oracle.cpp`) avec son vortex ; modèle d'instance dans `world/instances/instance_templates.json`. Pour une entrée
   ouverte à certaines phases de la lune seulement : `PassageSpec::lunarPhases` et, sur le vortex,
   `w.vortices.back().lunarPhases` (mêmes valeurs) ; pour une lueur propre à une phase, `PointLightDef::lunarPhase`.
   Modèles de porte prêts : `Oracle_Door_Grand_Phase_<p>` (fermée) et `Oracle_Gate_Grand_Open_Phase_<p>` (ouverte).
3. Inscrire la décision au lore (`regle_portails_cartes`, registre des décisions) et mettre ce document à jour.
