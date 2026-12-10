# La salle des Échos — donjon instancié de l'Oracle

Lot 2 de l'atelier du propriétaire du 07/12/2026 (`QUETES_DONJONS.md` §8). La salle unique de la v1.0.146 devient
l'arène finale d'un donjon de six sections. Lore v1.0.151, `LORE_BD.md` §16.77.

| | |
|---|---|
| Entrée | porte de l'est du rocher de l'Oracle (Royaumes `N000_E000`), quêtes `oracle_appel` et `oracle_echos` |
| Carte | Intérieurs `N000_E000`, un exemplaire par groupe, **5 joueurs** au plus (modèle `salle_echos`) |
| Succès | le Gardien des Échos vaincu (`kill:170`) |
| Échec | 10 minutes après l'entrée dans l'arène, ou le chant du Gardien mené à son terme |
| Durée visée | 25 à 45 minutes ; parcours de 650 m, 48 m de descente |
| Source | `tools/world_gen/lib/OracleEchoHall.cpp`, construit avec la boîte à outils (`BOITE_A_OUTILS.md`) |

## 1. Plan

Repère de l'arène (centre du lieu), x vers l'est, z vers le nord, en mètres.

```
   z
 116|        [S3 niche]
  90|        (Archives)====ouest=====(  Puits des  )[Seuil]====(coude)
    |            ||                  (  Questions  ) balcon       ||
  36|            ||                       ||   [S1 alcôve]        ||
  10|            ||                   (Palier)=====galerie=====(Chœur)
   0| (ARÈNE)==(Antichambre)
    +---0---------80-----------------178-190--------236---------300----> x
```

| # | Section | Centre (x, z) | Rayon | Sol (m) | Contenu |
|---|---|---|---|---|---|
| 1 | Seuil | 236, 90 | 14 | 348 | arrivée face au Puits, balcon, stèle des objectifs, sortie, arrivée du raccourci |
| — | couloir est, coude, couloir sud | — | 16 m de large | 348 → 340 | 3 échos errants |
| 2 | Salle du Chœur fêlé | 300, 10 | 16 | 340 | 3 Voix du Chœur fêlé (groupe lié) |
| — | galerie | — | 16 m de large | 340 → 338 | 3 échos errants, 1 sentinelle devant l'alcôve S1 |
| 3 | Palier | 178, 10 | 14 | 338 | répit (feu, paillasses), levier de l'alcôve |
| 4 | Puits des Questions | 190, 90 | 12 à 36 | 336 → 316 | rampe en hélice (240°), 4 échos errants, 1 sentinelle, trappe S2 |
| 5 | Archives | 80, 90 | 22 | 308 | Archiviste des Échos, 2 échos errants, 4 leviers, stèle de l'énigme, niche S3 |
| — | couloir de l'énigme | — | 16 m de large | 308 → 304 | herse des Archives, 1 sentinelle derrière elle |
| 6 | Antichambre | 80, 0 | 14 | 304 | répit (feu, bancs), coffre de l'énigme, levier du raccourci |
| 7 | Arène | 0, 0 | 28 | 300 | Gardien des Échos, 4 échos de cristal, zone de la minuterie, sortie |

Le relief n'a qu'un point tous les 4,9 m : les couloirs font 16 m de large, les parois sont les falaises de la masse
de roche (dessus à 420 m), et rien ne se pose à moins de 5 m d'une paroi (le sol s'y incline). Le générateur
contrôle lui-même que créatures, mécanismes, passages et arrivée sont sur un sol plat (avertissement sinon).

## 2. Rencontres

Comportements dans `game/data/encounters/encounters.json` (moteur : `src/shardd/gameplay/encounter/EncounterRuntime.h`).

| Rencontre | Créature | Règle |
|---|---|---|
| `choeur_fele` | 3 × Voix du Chœur fêlé (176) | groupe lié : les trois doivent tomber en 12 s, sinon les mortes se relèvent (une Voix relevée ne donne plus ni butin ni expérience) |
| `archiviste_echos` | Archiviste des Échos (174) | à 70 % : 3 porteurs de mémoire (175), bouclier tant qu'ils vivent ; à 35 % : 2 porteurs, puis 1 toutes les 15 s tant que ces deux-là vivent (4 vivants au plus ; ces renforts ne donnent ni butin ni expérience) |
| `gardien_echos` | Gardien des Échos (170) | à 60 % (« éclats ») : 4 échos de cristal (171), bouclier tant qu'ils vivent ; à 25 % (« chant ») : 3 échos résonants (173) et incantation de 25 s, interrompue si les trois meurent, sinon échec de l'exemplaire |

| Archétype | Nom | Niveau | Vie | Rôle |
|---|---|---|---|---|
| 170 | Gardien des Échos | 20 | 4 200 | boss |
| 171 | Écho de cristal | 18 | 520 | garde de l'arène, renforts de la phase « éclats » |
| 172 | Écho errant | 18 | 420 | couloirs, rampe |
| 173 | Écho résonant | 19 | 480 | renforts de la phase « chant » |
| 174 | Archiviste des Échos | 20 | 2 200 | mini-boss des Archives |
| 175 | Porteur de mémoire | 18 | 340 | renforts de l'Archiviste |
| 176 | Voix du Chœur fêlé | 19 | 900 | groupe lié |
| 177 | Sentinelle de cristal | 19 | 820 | élite devant les herses et la trouée du Puits |

Tous utilisent le modèle provisoire `nains` à des échelles différentes. Le golem de cristal du Gardien sera livré
dans une PR à part.

## 3. Objets à deux états

Identifiants dans `world/interieurs/mechanisms.json` (généré), préfixe `salle_echos_`.

| Identifiant | Nature | Effet |
|---|---|---|
| `levier_alcove` | levier (Palier) | lève `herse_alcove` |
| `herse_alcove` | herse (galerie) | ferme l'alcôve S1 |
| `levier_a` … `levier_d` | leviers (Archives) | énigme : marqués de 2, 4, 1 et 3 lueurs ; ordre attendu c, a, d, b |
| `herse_archives` | herse à suite | se lève quand les quatre leviers sont abaissés dans l'ordre des lueurs ; une erreur remet tout à zéro ; événement `salle_echos:enigme` |
| `trappe_puits` | trappe (rampe, bord extérieur) | ouverte, elle mène au fond du Puits (passage `trappe_descente`) |
| `levier_raccourci` | levier (Antichambre) | ouvre les passages `raccourci_aller` (Seuil → Antichambre) et `raccourci_retour` |
| `coffre_alcove`, `coffre_puits`, `coffre_niche` | petits coffres des secrets | butin 9001, 9002, 9003 ; événement `salle_echos:secret` |
| `coffre_enigme` | gros coffre (Antichambre) | butin 9004, tiré entre les joueurs du groupe (besoin / envie / passe) |
| `zone_arene` | zone de 7 m à l'entrée de l'arène | événement `enter:arene` : départ de la minuterie, message d'éveil du Gardien |

Les deux herses ferment une baie de 8 m entre deux pans de paroi sculptée. Un petit coffre donne son propre
butin à chaque joueur vivant présent dans l'exemplaire. Le gros coffre de l'Antichambre met chaque objet au tirage
entre les joueurs présents (règle : `docs/world/BOITE_A_OUTILS.md` §8, « Petit coffre, gros coffre ») ; joué seul,
il donne son butin sans question.

## 4. Secrets et raccourci

| | Où | Comment |
|---|---|---|
| S1 | alcôve au nord de la galerie | abaisser le levier du Palier, puis revenir sur ses pas |
| S2 | fond du Puits des Questions | ouvrir la trappe au bord extérieur de la rampe (angle nord-est) ; un vortex ramène sur la rampe |
| S3 | niche au nord des Archives | traverser le grand cristal du fond de la salle (sans collision) ; dalle gravée qui annonce le chant du Gardien |
| Raccourci | Antichambre ↔ Seuil | abaisser le levier de l'Antichambre ; le retour rapide sert après une défaite dans l'arène |

## 5. Objectifs, minuterie, butin

`game/data/world/instances/instance_templates.json`, modèle `salle_echos`. Les objectifs sont facultatifs
(`objectives_required` absent) : seul le Gardien décide du succès.

| Objectif | Événement | Nombre |
|---|---|---|
| Chœur fêlé réduit au silence | `encounter:choeur_fele:done` | 1 |
| Énigme des Archives | `salle_echos:enigme` | 1 |
| Archiviste des Échos | `kill:174` | 1 |
| Secrets de la salle | `salle_echos:secret` | 3 |
| Gardien des Échos | `kill:170` | 1 |

Minuterie : `{ "type": "timer", "seconds": 600, "after_event": "enter:arene" }`. Elle ne part qu'au premier joueur
entré dans l'arène ; avant, le groupe explore sans limite de temps.

Butin (`game/data/loot/loot_tables.txt`) : sources 170, 172, 174, 176, 177 pour les créatures, 9001 à 9004 pour les
coffres. Aucun objet nouveau : potions, gâteaux et pièces d'équipement existants.

**Difficultés** (lot 5, 10/12/2026) : la salle se joue aussi en héroïque (niveau 22) et en mythique (niveau 25),
sans changer de lieu. Le premier joueur entré fixe celle de l'exemplaire de son groupe (`/difficulte`).
Coefficients, exploits et règles : [`OPERATIONS.md`](OPERATIONS.md) §7.

| Difficulté | Vie | Dégâts | Expérience | Minuterie de l'arène | Tirages de butin en plus par coffre |
|---|---|---|---|---|---|
| normale | 100 % | 100 % | 100 % | 10 min | 0 |
| héroïque | 160 % | 135 % | 150 % | 9 min | 1 |
| mythique | 240 % | 180 % | 220 % | 8 min | 2 |

## 6. Régler le donjon

| Pour changer | Modifier |
|---|---|
| vie, dégâts, niveau d'une créature | `game/data/creatures/archetypes.json` (170 à 177) |
| seuils de phase, renforts, durée du chant, fenêtre du Chœur | `game/data/encounters/encounters.json` |
| capacité, durée de la minuterie, objectifs, difficultés (clé `difficulties`) | `game/data/world/instances/instance_templates.json` |
| butin | `game/data/loot/loot_tables.txt` |
| plan, positions, ordre de l'énigme, décor | `tools/world_gen/lib/OracleEchoHall.cpp` (constantes en tête de fichier), puis régénérer la carte `interieurs` |

Les quatre premiers sont lus par le shard seul : un redémarrage du shard suffit. Le dernier change les fichiers de
la cellule : client et shard doivent recevoir la même génération.

## 7. Écarts avec le projet d'atelier

- Le chant du Gardien s'interrompt en abattant trois échos résonants, et non en brisant des cristaux : le jeu n'a
  pas encore d'objet destructible.
- La première phase du Gardien n'a pas d'« écho d'attaque » (attaque rejouée après un délai) : les créatures n'ont
  qu'une attaque de base.
- Le Gardien garde son modèle provisoire ; le golem de cristal est reporté.
- L'ouverture d'un mécanisme n'a pas de son.
- Les vortex du raccourci n'apparaissent qu'une fois le levier abaissé (09/12/2026) : au Seuil, on ne voit d'abord
  que le vortex violet de la sortie.
- Aucun exploit n'est attaché au donjon.

## 8. Tests

| Test | Vérifie |
|---|---|
| `world_gen_tests` (`TestInterieursV1146`) | parcours praticable de l'arrivée à l'arène, plus de 550 m ; ordre Chœur, Archiviste, Gardien ; fond du Puits inaccessible à pied ; énigme, herses, raccourci sans boucle, deux sorties, sol plat |
| `world_gen_tests` (`TestBoiteAOutils`) | outils d'objets à deux états |
| `mechanisms_tests` | états, leviers, suites ordonnées, coffres, zones |
| `encounter_runtime_tests` | phases, bouclier, incantation, vagues, groupe lié |
| `instance_directory_tests` | minuterie lancée par un événement |
| `build-linux` (génération de la carte Intérieurs) | `mechanisms.json`, passage du raccourci, minuterie à l'arène |
