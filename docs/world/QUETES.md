# Moteur de quêtes

Lot 3 de l'atelier du 07/12/2026 (`QUETES_DONJONS.md` §8), réponses du propriétaire du 08/12/2026. Lore v1.0.152,
`LORE_BD.md` §16.78. Ce document décrit ce que le jeu sait faire d'une quête et comment en écrire une.

| Fichier | Rôle | Lu par |
|---|---|---|
| `game/data/quests/quest_definitions.json` | règles des quêtes | shard |
| `game/data/quests/quest_texts.fr.json` | titre, description, texte de fin, libellé de chaque étape | client |
| `game/data/quests/quest_givers.json` | quêtes proposées et rendues par PNJ | client |
| `game/data/dialogues/<id>.json` | conversation du PNJ | client |
| `world/<carte>/quest_spots.json` (généré) | points et objets de quête | shard |
| `world/<carte>/quest_routes.json` (généré, lot 3 bis) | trajets d'escorte, gardes d'infiltration | shard |
| `world/<carte>/quest_poi.json` (généré) | repères de la minicarte | client |

## 1. Décisions du propriétaire (08/12/2026)

| Sujet | Décision |
|---|---|
| Aide sur une quête déjà finie | 25 % de l'expérience de la quête, une fois par jour et par quête, sans or ni objet |
| Quête échouée | échec définitif pour ce personnage |
| Exception | une quête journalière, hebdomadaire, à délai de reprise ou répétable revient à sa remise à zéro |
| Conditions non remplies | la quête est montrée grisée chez le PNJ, avec la raison |
| Escorte et infiltration | lot 3 bis |

## 2. Clés d'une quête

Clés d'avant le lot 3 : `id`, `giver`, `turnIn`, `prereqs`, `excludes`, `steps`, `rewards`, `repeat`, `cooldownHours`,
`autoComplete`, `partyShared`. Toutes les clés ci-dessous sont facultatives ; sans elles, une quête se comporte
comme avant.

| Clé | Valeurs | Effet |
|---|---|---|
| `kind` | `secondary` (défaut), `main`, `group`, `faction`, `dungeon`, `raid`, `periodic`, `event` | type affiché dans le journal ; aucune règle |
| `factions` | liste d'identifiants de `game/data/races/factions.json` | seules ces factions peuvent accepter |
| `classes` | liste d'identifiants de classe | seules ces classes peuvent accepter |
| `minLevel`, `maxLevel` | entiers, 0 = sans borne | niveau du personnage, bornes incluses |
| `timeLimitSeconds` | entier, 0 = sans délai | délai à partir de l'acceptation ; dépassé, la quête échoue |
| `failOnDeath` | booléen | la mort du personnage fait échouer la quête en cours |
| `lunarPhases` | liste d'entiers 0..7, sans doublon (12/12/2026) | la quête ne s'accepte que pendant ces phases de la lune ; hors de ces phases, elle est grisée chez le PNJ (« pas a cette phase de la lune ») ; une quête déjà acceptée n'est jamais retirée |

Phases de la lune (cycle des portes, `src/shared/world/LunarCalendar.h`) : 0 nouvelle lune, 1 premier croissant,
2 premier quartier, 3 gibbeuse croissante, 4 pleine lune, 5 gibbeuse décroissante, 6 dernier quartier, 7 dernier
croissant. Ce sont les phases des huit grandes portes de l'Oracle (N 0, NE 1, E 2, SE 3, S 4, SO 5, O 6, NO 7). Un
cycle complet dure 16 jours de jeu (`game.worldclock.lunar_period_game_days`), soit 16 h réelles au rythme par
défaut : chaque phase dure 2 jours de jeu (2 h réelles). Le shard calcule la phase comme le master (horloge monde,
mêmes clés de configuration) ; les réglages faits à chaud au master (`/settime`, `/timescale`, `/pausetime`) ne
sont pas vus du shard, comme pour les horaires des PNJ. `/sky moon <0..15>` ne change que l'affichage local (lueur
des portes comprise), pas les conditions.

Les conditions lunaires s'écrivent à la main, comme `factions`, sur décision du propriétaire (pas de recopie
depuis le lore).

`kind` vient du lore quand la quête y a une fiche : voir §9.

## 3. Objectifs

Une quête a une ou plusieurs étapes, remplies dans n'importe quel ordre. Elle est prête à rendre quand toutes le
sont.

| `type` | `target` | `requiredCount` | Crédité quand |
|---|---|---|---|
| `kill` | `mob:<archétype>` | nombre | la créature est tuée (ou une créature dont `behavior.countsAs` désigne cet archétype : le vieux mâle compte parmi les sangliers) |
| `collect` | `item:<id>` | nombre | l'objet est ramassé |
| `talk` | `npc:<id>` | 1 | le joueur parle au PNJ |
| `enter` | `zone:<id>`, `instance:<modèle>` | 1 | le joueur entre dans la zone ou l'exemplaire |
| `interact` | `mechanism:<id>` ou `object:<id>` | nombre | un objet à deux états est ouvert, ou un objet de quête est utilisé |
| `investigate` | `object:<id>` | nombre | comme `interact` (habillage : indice examiné) |
| `rescue` | `object:<id>` | nombre | comme `interact` (habillage : prisonnier libéré) |
| `explore` | `spot:<id>` | 1 | le joueur, vivant, est dans le point |
| `deliver` | `npc:<id>`, plus `item` | nombre d'objets | le joueur parle au PNJ : les objets quittent son sac |
| `craft` | `recipe:<id>` | nombre | la fabrication de la recette est terminée |
| `survive` | `spot:<id>` | secondes | une seconde par seconde passée vivant dans le point |
| `defend` | `spot:<id>`, plus `waves` | 1 | toutes les vagues sont abattues |

Détails :

- **Course** : une étape `explore` dans une quête à `timeLimitSeconds`. Le délai s'arrête quand la quête est prête
  à rendre.
- **Survie** : le compte s'arrête hors du point et reprend au retour. Ajouter `failOnDeath` pour que la mort soit
  un échec.
- **Remise** : une remise partielle est acceptée ; le reste est demandé à la visite suivante.
- **Défense** : `waves` est une liste `{ "archetype": 162, "count": 3 }`. La première vague part quand un joueur
  qui a l'étape entre vivant dans le point ; la suivante part quand la précédente est abattue ou après
  `waveIntervalSeconds` (défaut 25). La défense est perdue quand plus aucun participant n'est vivant dans le point
  pendant 8 secondes : la quête de chaque participant échoue et les créatures sont retirées. Tout participant
  encore dans le point, vivant ou tombé, est crédité à la réussite.
- **Objet à deux états** : `mechanism:<id>` n'est crédité qu'à l'ouverture. Dans le monde persistant, un levier
  déjà abaissé par un autre joueur n'est plus proposé jusqu'à sa fermeture (`reset_seconds`). Pour un objet que
  chacun doit pouvoir utiliser à tout moment, préférer un objet de quête (`object:<id>`).
- **Groupe** : avec `partyShared`, tuer, collecter, parler, entrer, interagir et fabriquer créditent aussi les membres du
  groupe à moins de 30 m. Explorer et survivre se gagnent chacun pour soi ; une défense crédite chaque participant.

## 4. États et historique

| État | Sens |
|---|---|
| verrouillée | préalables non remplis, ou quête exclusive déjà choisie |
| proposée | chez le PNJ, acceptable si les conditions sont remplies |
| en cours | acceptée |
| à rendre | étapes remplies |
| terminée | rendue et récompensée |
| échouée | délai dépassé, mort, défense perdue |

| Action | Effet |
|---|---|
| Abandon (journal, deux clics) | la quête redevient proposée, la progression est perdue ; ce n'est pas un échec |
| Échec d'une quête unique | définitif ; les quêtes dont elle est le préalable restent verrouillées, et sa rivale exclusive aussi |
| Échec d'une quête périodique | de nouveau proposée à sa remise à zéro |

Pour chaque quête et chaque personnage, le shard garde : nombre de réussites, d'échecs, d'abandons, d'aides, heure
d'acceptation, heure du dernier échec. Ces compteurs sont dans l'instantané du personnage (format de quêtes 3,
additif : une sauvegarde plus ancienne se charge avec des compteurs à zéro, sauf une réussite pour une quête déjà
terminée).

**Aide après réussite** : quand un joueur termine une quête, chaque membre de son groupe présent à moins de 30 m,
sur la même carte, qui avait déjà terminé cette quête touche 25 % de son expérience, une fois par jour UTC et par
quête. Réglage : `server.quest.help_reward_percent` (défaut 25).

Conséquence de l'échec définitif pour l'écriture des quêtes : une quête qui peut échouer (délai, `failOnDeath`,
défense) ne doit pas être le préalable d'une autre, et le PNJ doit prévenir le joueur.

Recours du maître du jeu : `/gmquest reset <quête> [joueur]` efface l'état de la quête (échec compris) et la rend
de nouveau proposable ; `/gmquest add` et `/gmquest complete` passent par les mêmes horodatages et compteurs que
le jeu normal.

## 5. Points et objets de quête

Posés par la boîte à outils (`BOITE_A_OUTILS.md`) dans le générateur du lieu :

| Outil | Pose | Cible |
|---|---|---|
| `PlaceQuestSpot(w, id, nom, p, sol, rayon)` | un disque invisible | `spot:<id>` |
| `PlaceQuestObject(w, id, libellé, message, p, sol, lacet, mesh, portée)` | un objet du décor, utilisable à la touche E | `object:<id>` |

Un objet de quête n'a pas d'état : chaque joueur peut l'utiliser, autant de fois qu'il veut. Le client affiche son
message ; le shard vérifie la portée et crédite l'objectif. Au démarrage, le shard signale dans son journal toute
étape qui vise un point ou un objet absent de `quest_spots.json`.

## 6. Interface

| Écran | Changement |
|---|---|
| Journal | type de la quête sous son titre ; « Temps restant » pour une quête à délai (rouge sous 30 s) ; bouton « Abandonner la quête », confirmé par un second clic |
| PNJ | une quête dont les conditions ne sont pas remplies est grisée, sans bouton, avec la raison : autre faction, autre classe, niveau trop bas, niveau trop élevé |
| Discussion | messages du shard : délai écoulé, mort, vague en cours, position tenue ou tombée, aide récompensée |
| Minicarte | repères des points et objets de quête |

Une quête échouée ou terminée quitte le journal.

## 7. Chaîne d'essai : le Champ des épreuves

Au camp de l'Oracle (Royaumes `N000_E000`), sur la plaine au-delà des tentes, à 460 m du rocher : le Maître des
épreuves. Source : `tools/world_gen/lib/OracleTrials.cpp`.

Le camp est un lieu neutre (ni faune ni monstre à moins de 700 m du rocher). La fosse et l'autel, où l'on se bat,
sont donc sur un pré à 745 m, dans l'axe du champ.

| Quête | Objectif éprouvé | Étapes | Conditions |
|---|---|---|---|
| `epreuve_reperage` Le tour du champ | explorer | 3 cairns | — |
| `epreuve_indices` Ce que la plaine raconte | enquêter, sauver | 3 indices, 1 cage | après le tour |
| `epreuve_reserve` La réserve du veilleur | interagir, remettre | levier (ouvre le coffre : 3 potions), 3 potions au veilleur | après le tour |
| `epreuve_maitrise` Le mot du veilleur | parler | veilleur de la grande porte | après les indices et la réserve |
| `epreuve_course` Le fanion avant la cendre | course | fanion à 200 m en 150 s | après le tour ; peut échouer |
| `epreuve_fosse` Quarante battements | survivre | 40 s dans la fosse (4 scorpions) | après le tour ; la mort est un échec |
| `epreuve_autel` Tenir l'autel | défendre | 3 vagues (3 gobelins, 3 scorpions, 2 ogres) | après le tour ; niveau 8 ; groupe |
| `epreuve_serment_ombre` | condition de faction | parler au veilleur | Lune Noire, Légion, Serpent, Dzorak |
| `epreuve_serment_lumiere` | condition de faction | parler au veilleur | Lumière, Justice, Dragons, Empire, Elfes, Nains |

Les trois quêtes qui peuvent échouer ne sont le préalable d'aucune autre. L'objectif `craft` n'a pas de quête
d'essai : les recettes actuelles demandent un métier et des ingrédients qu'un personnage d'essai n'a pas.

## 8. Écrire une quête

1. Créer sa fiche dans l'éditeur du lore (Quêtes), identifiant `quest_<id>`.
2. Poser dans le générateur du lieu les points et objets de quête dont elle a besoin (§5), le PNJ s'il est nouveau.
3. Ajouter la quête à `quest_definitions.json` (§2, §3), ses textes à `quest_texts.fr.json` (un libellé par étape,
   avec `{current}` et `{required}`), ses entrées à `quest_givers.json`.
4. Lancer `python tools/lore/sync_quests.py` (§9).
5. Régénérer la carte si le générateur a changé.

## 9. Lien avec le lore

`tools/lore/sync_quests.py` relie la quête jouable `<id>` à la fiche `quest_<id>` et écrit sa clé `kind` :

| Fiche du lore | `kind` |
|---|---|
| environnement « donjon » | `dungeon` |
| catégorie « histoire_principale » | `main` |
| catégorie « faction » | `faction` |
| genre « group » ou plus d'un joueur | `group` |
| répétable | `periodic` |
| autre | aucune clé (`secondary`) |

Les factions de la fiche ne sont pas recopiées : restreindre une quête déjà jouable changerait le jeu pour les
personnages en place. Le script liste les écarts ; la clé `factions` s'écrit à la main. La CI lance
`sync_quests.py --check`.

## 10. Réseau et déploiement

| Élément | Changement |
|---|---|
| `kProtocolVersion` | 23 → 24 : client, shard et master en lock-step |
| `QuestDelta` (13) | + type de la quête, + secondes restantes |
| `QuestGiverList` (92) | + raison du refus par entrée |
| `QuestAbandonRequest` (112) | nouveau, client → shard |
| `TalkRequest` (12) | cible `object:<id>` pour un objet de quête |
| `StealthAlert` (115) | lot 3 bis, shard → client : jauge d'alerte ; ajout additif, sans changement de version |

## 11. Tests

| Test | Vérifie |
|---|---|
| `quest_runtime_tests` | clés, conditions, nouveaux objectifs, remise, délai, mort, abandon, échec définitif, remise à zéro d'une périodique, aide, exclusion |
| `quest_defense_tests` | vagues, intervalle, défense tenue, défense perdue, délai de grâce |
| `quest_spots_tests` | lecture de `quest_spots.json`, disque, portée |
| `quest_escort_tests` | marche, attente, abandon, mort du PNJ, arrivée |
| `quest_stealth_tests` | cône de vision, mi-portée accroupi, jauge, alerte et délai de l'alarme |
| `quest_routes_tests` | lecture de `quest_routes.json`, entrées invalides, bornes |
| `character_persistence_quest_compat_tests` | format 3, compatibilité des formats 1 et 2 |
| `server_protocol_tests` | messages de quête étendus, abandon |
| `ui_model_quest_giver_tests`, `quest_ui_radar_tests` | modèle du client, libellés, décompte |
| `world_gen_tests` | champ des épreuves, outils de quête, cibles des quêtes présentes dans la cellule |
| `tools/lore/test_editor_fiches.py` | champ contre-quête de l'éditeur |

## 12. Limites

- Escorte et infiltration : §13.
- Les étapes d'une quête ne sont pas ordonnées.
- Le shard ne vérifie pas la distance au PNJ pour accepter, rendre ou remettre (comme avant ce lot).
- Deux quêtes qui défendent le même point partagent les vagues de la première.
- Le délai d'une quête court aussi quand le joueur est déconnecté.

## 13. Escorte et infiltration (lot 3 bis)

Décisions du propriétaire du 09/12/2026.

| N° | Décision |
|---|---|
| Q1 a | le personnage escorté peut mourir : sa mort fait échouer l'escorte |
| Q2 a | il suit seul un trajet fixe et s'arrête si aucun participant n'est à moins de 25 m |
| Q3 a | une escorte ou une infiltration ratée se retente après un délai (`retrySeconds`, 600 s pour les épreuves) |
| Q4 a | un garde voit dans un cône devant lui (120°) ; les gardes déjà en jeu gardent leur cercle |
| Q5 a | accroupi (Ctrl), le joueur n'est vu qu'à la moitié de la portée |
| Q6 a, C2 | jauge d'alerte : vu 3 s, le joueur est repéré et attaqué, il peut se défendre ; la quête n'échoue qu'à l'alerte générale (garde encore vivant 8 s après, ou second garde qui repère) |
| Q7 a | deux épreuves de plus chez le Maître des épreuves |
| Q8 b | chariot : livré le 10/12/2026 — le pèlerin mène son chariot bâché (`wagon_archetype` 183, objet mobile : [`BOITE_A_OUTILS.md`](BOITE_A_OUTILS.md) §11) |

### Clés et objectifs

| Élément | Rôle |
|---|---|
| `retrySeconds` (quête) | délai après un échec au bout duquel la quête est de nouveau proposée ; 0 = échec définitif |
| étape `escort`, `target` `escort:<id>` | créditée quand le PNJ de l'escorte `<id>` arrive au bout de son trajet |
| étape `infiltrate`, `target` `spot:<id>`, `alertZone` | créditée quand le point est atteint ; l'alerte générale de la zone gardée `alertZone` fait échouer la quête tant que l'étape n'est pas remplie |

### Escorte

| Moment | Ce qui se passe |
|---|---|
| Ouverture | un participant vivant, la quête en cours, à moins de 25 m du départ : le PNJ apparaît |
| Marche | le PNJ va de point en point ; sans participant à 25 m, il attend |
| Embuscade | à un point du trajet, des créatures surgissent autour du PNJ et le frappent ; elles se retournent contre le joueur qui les attaque |
| Blessure | les participants sont prévenus quand le PNJ perd la moitié, puis les trois quarts de sa vie |
| Arrivée | crédit à chaque participant à moins de 40 m |
| Échec | PNJ mort, ou laissé seul 90 s : la quête échoue pour les participants |

Le PNJ escorté n'est pas attaquable par les joueurs. PNJ, chariot et créatures d'embuscade quittent le monde à la fin.

### Infiltration

| Élément | Règle |
|---|---|
| Gardes | n'existent que tant qu'un joueur s'infiltre dans la zone, à moins de 250 m ; retirés 60 s après |
| Ronde | un point : garde posté, tourné vers `yaw_deg` ; plusieurs : aller-retour |
| Vision | cône de `vision_deg` degrés, portée `range_m`, moitié pour un joueur accroupi ; au contact, toujours vu |
| Jauge | monte en 3 s dans le cône, retombe en 3 s hors du cône ; visible à l'écran quand un garde regarde le joueur |
| Repéré | le garde attaque ; la zone a 8 s avant l'alarme |
| Garde abattu à temps | retour au calme, les jauges repartent de zéro ; il revient 45 s plus tard |
| Alerte générale | garde encore vivant après 8 s, ou second garde qui repère : les infiltrations de la zone échouent |
| Autres joueurs | un joueur sans la quête n'est ni vu ni attaqué par ces gardes |

### Outils et fichiers

| Élément | Rôle |
|---|---|
| `PlaceEscortRoute` | trajet, PNJ, embuscades → `quest_routes.json` |
| `PlaceGuard` | garde posté ou en ronde d'une zone → `quest_routes.json` |
| `quest_poi.json` | départ de l'escorte (`escort:<id>`) ; les gardes n'y figurent pas (fichier livré au client) |
| `src/shardd/gameplay/quest/QuestEscort.h`, `QuestStealth.h` | règles pures |
| `src/shardd/world/QuestRoutes.h` | lecture de `quest_routes.json` |
| `src/shardd/app/ServerAppQuestRoutes.cpp` | PNJ escorté, embuscades, gardes, alerte |

### Épreuves

| Quête | Objectif | Lieu |
|---|---|---|
| `epreuve_escorte` — Le pas du pèlerin | `escort:epreuve_pelerin`, trois pillards au point 2 | de la borne de départ à la borne des pèlerins, au-delà du pré |
| `epreuve_ombre` — L'ombre de l'enclos | `spot:epreuve_enclos`, zone `epreuve_enclos` | enclos gardé : deux gardes postés, deux en ronde |

### Limites

- Chariot : il suit son conducteur à 4,5 m, sans attelage ni roues qui tournent, et sans collision (on le traverse). Les pillards ne s'en prennent qu'au pèlerin.
- Le shard ne connaît pas les murs : un garde voit à travers. Portées courtes, pas de cloison que le joueur longe.
- Escortes et gardes ne vivent que dans le monde persistant, pas dans un exemplaire de carte instanciée.
- La plaque du PNJ escorté ne montre pas ses points de vie ; des messages préviennent de ses blessures.
- Le délai de nouvelle tentative s'applique quand le joueur reparle au PNJ ou se reconnecte.

## 14. Mission d'opération et quêtes réservées (10/12/2026)

| Sujet | Règle |
|---|---|
| Étape `operation` | cible `operation:<opération>:<mission>` (`game/data/operations/operations.json`). Créditée quand la mission réussit ; la quête échoue quand la mission est manquée et se propose de nouveau après `retrySeconds`. Mode d'emploi : [`OPERATIONS.md`](OPERATIONS.md) |
| Quêtes de la Lune | `lune_accueil`, `lune_vers`, `lune_mere` portent `"factions": ["lune_noire"]`, comme leurs fiches du lore. La condition se vérifie à l'acceptation : un personnage d'une autre faction qui avait déjà la quête la termine |
| Difficulté d'un donjon | sans effet sur les quêtes : l'événement d'entrée reste `instance:<modèle>`, quelle que soit la difficulté |
