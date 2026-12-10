# Opérations multifactions et difficultés de donjon

Lore v1.0.155 (lots 4 et 5 de l'atelier « quêtes, donjons, raids », livrés le 10/12/2026 ; LORE_BD §16.81).
Règle du lore : `regle_quetes_donjons_operations`. Ce document dit comment une **opération** se joue, comment en
écrire une, et comment un donjon se décline en **difficultés**.

> Le propriétaire a demandé le 10/12/2026 de tout terminer en une livraison, en autonomie. Les réglages chiffrés
> de ce document (durées, coefficients, répartition des factions) sont des choix d'atelier : ils se changent dans
> les données, sans toucher au code, et restent à confirmer en jeu.

## 1. Ce qu'est une opération

Une opération réunit, autour d'un même événement, les **missions** de plusieurs factions.

| Principe du document de conception | En jeu |
|---|---|
| Chaque faction informée accepte ou refuse ; refuser n'est pas un échec | une mission est une **quête** réservée à des factions (clé `factions`) ; ne pas la prendre ne coûte rien |
| Chaque mission a ses conditions de réussite et d'échec ; plusieurs peuvent réussir | trois buts : livrer, garder, empêcher (§3) |
| Un objet disputé est unique et suivi par le serveur | un seul objet, posé, porté ou à terre ; c'est le shard qui sait où il est |
| Une opération a une durée maximale | `duration_seconds`, puis un repos (`cooldown_seconds`) avant la tenue suivante |
| Historique de participation | celui des quêtes ([`QUETES.md`](QUETES.md) §4) |
| Deux factions dans le même exemplaire de donjon | clé `shared` d'un modèle d'instance (§6) |

## 2. Déroulement, vu du joueur

1. Le joueur prend la quête de sa mission chez le donneur. Une quête d'une autre faction lui apparaît grisée.
2. Il entre dans l'**aire** de l'opération. S'il est le premier, l'opération commence : l'objet apparaît à son
   point de repos. Un suivi s'affiche à droite (sa mission, où est l'objet, les minutes restantes).
3. Près de l'objet, la touche **E** le prend. `/poser` le lâche.
4. L'objet **échappe** à qui le porte plus de `carry_seconds` : il tombe à ses pieds. Celui qui l'a lâché doit
   attendre `repick_seconds` avant de le reprendre. On se relaie donc, ou un rival le ramasse.
5. Le porteur lâche aussi l'objet s'il tombe, sort de l'aire, entre dans un donjon ou se déconnecte.
6. Un objet resté à terre `return_seconds` retourne à son point de repos.
7. L'opération se clôt à la première livraison, ou quand toutes les missions sont jouées, ou à la fin du temps.
   Mission réussie : l'étape de la quête est créditée, il reste à la rendre. Mission manquée : la quête échoue
   et se propose de nouveau après son `retrySeconds`.

Le jeu n'a pas besoin de combat entre joueurs pour qu'une opération se dispute : la règle du port limité et de la
reprise différée en tient lieu.

## 3. Les trois buts de mission

| But | Clé | Réussite | Échec |
|---|---|---|---|
| Livrer | `"goal": "deliver"`, `delivery_spot` | le porteur, membre de la mission, entre dans la zone de livraison | un autre camp livre, ou le temps s'écoule |
| Garder | `"goal": "hold"`, `hold_seconds` | les membres de la mission cumulent ce temps, objet en main ; la mission réussit aussitôt et l'opération continue | l'objet est livré avant, ou le temps s'écoule |
| Empêcher | `"goal": "deny"` | le temps s'écoule sans aucune livraison | une livraison a lieu |

Un membre d'une mission « empêcher » peut porter l'objet (pour le tenir loin des autres) : cela ne marque rien.
Un joueur dont la mission est déjà réussie ou manquée ne peut plus prendre l'objet.

## 4. Première opération : le reliquaire disputé

Lieu : la **lice du reliquaire**, au camp de l'Oracle, au-delà du pré des épreuves, à droite de l'axe du champ
(l'enclos gardé est à gauche). Un cercle de six pierres runiques et quatre braseros ; à 170 m de part et d'autre,
le cairn de l'Aube et le cairn du Crépuscule. Donneur : le Maître des épreuves. Prérequis : `epreuve_reperage`.

| Quête | Factions | Mission |
|---|---|---|
| `epreuve_reliquaire_aube` | Lumière, Justice, Chevaliers-Dragons | porter le reliquaire au cairn de l'Aube |
| `epreuve_reliquaire_crepuscule` | Lune Noire, Légion, Serpent, Dzorak | porter le reliquaire au cairn du Crépuscule |
| `epreuve_reliquaire_veille` | Empire, Elfes, Nains | garder le reliquaire en main 60 s en tout |

| Réglage | Valeur |
|---|---|
| Durée maximale | 10 min |
| Repos | 5 min |
| Port continu | 12 s |
| Reprise par le même joueur | 20 s |
| Retour d'un objet à terre | 45 s |
| Aire | 210 m autour du reliquaire |
| Zone de livraison | 6 m autour de chaque cairn |
| Quête | journalière ; nouvelle tentative 10 min après un échec |

À 9 m/s, 12 s de port font environ 108 m : un cairn à 170 m demande au moins deux ports. Un joueur seul y
arrive (porter, attendre 20 s près de l'objet tombé, reprendre) : l'accès ne dépend pas du nombre de joueurs.

## 5. Écrire une opération

1. **Lieu** (générateur, [`BOITE_A_OUTILS.md`](BOITE_A_OUTILS.md)) : un point de quête pour l'aire, dont le rayon
   est celui de l'aire (`PlaceQuestSpot`), un point de quête par zone de livraison, un décor qui marque chacun, et
   un repère par mission pour le suivi du client (`PlaceQuestPoi(w, "operation:<opération>:<mission>", position)`).
2. **Objet** : un archétype « objet mobile » (`"model": { "prop": "<id>" }`, [`BOITE_A_OUTILS.md`](BOITE_A_OUTILS.md)
   § Objets mobiles), d'ambiance, non attaquable, avec `"talkTarget": "operation:<opération>"` pour la touche E.
3. **Opération** : une entrée de `game/data/operations/operations.json` (les clés sont décrites dans son
   `_comment` et dans `src/shardd/gameplay/operation/OperationRuntime.h`).
4. **Quêtes** : une quête par mission, clé `factions`, étape `{ "type": "operation", "target":
   "operation:<opération>:<mission>" }`, `retrySeconds` pour la nouvelle tentative, `repeat` si elle revient.
   Textes dans `quest_texts.fr.json`, donneur dans `quest_givers.json`, fiche `quest_<id>` au lore.
5. Régénérer la carte, lancer les tests (§8).

Une opération dont un point de quête manque (carte pas encore régénérée) est **écartée** au démarrage du shard
et citée dans son journal : rien d'autre n'est bloqué. Une quête qui vise une mission inconnue y est citée aussi.

## 6. Exemplaire partagé (contre-donjon)

Clé `"shared": true` d'un modèle de `world/instances/instance_templates.json` : tous les groupes, quelle que soit
leur faction, rejoignent **le même** exemplaire au lieu d'en ouvrir un chacun. La capacité reste celle du modèle.
C'est ce que demande le Tertre des Rois Noyés ([`QUETES_DONJONS.md`](QUETES_DONJONS.md) §3). Le moteur est prêt
et testé ; aucune carte ne l'emploie encore, et aucune opération ne se tient dans un exemplaire (§9).

## 7. Difficultés de donjon

Un même donjon se joue en difficulté normale, héroïque ou mythique, **sans changer de lieu**.

| Sujet | Règle |
|---|---|
| Choix | `/difficulte normale`, `/difficulte héroïque`, `/difficulte mythique` ; `/difficulte` seul rappelle le choix. Vaut pour la session |
| Qui décide | le **premier** joueur entré : il ouvre l'exemplaire de son groupe dans sa difficulté ; les suivants le rejoignent tel quel |
| Niveau requis | `min_level` : seulement pour **ouvrir** l'exemplaire. Trop bas, le joueur n'est pas refusé : sa demande retombe en normale (il en est prévenu) ; rejoindre l'exemplaire de son groupe reste libre |
| Changer | sortir et laisser l'exemplaire se refermer (10 min vide), puis rouvrir |
| Affichage | la difficulté suit le nom du lieu dans le suivi de donjon, et dans le message d'entrée |
| Donjon sans cette difficulté | il s'ouvre en normale, le joueur en est prévenu |

Déclaration, dans le modèle d'instance (la difficulté normale existe toujours sans être déclarée) :

```json
"difficulties": [
  { "id": "heroic", "label": "héroïque", "health": 1.6, "damage": 1.35, "xp": 1.5, "timer": 0.9,
    "loot_rolls": 1, "min_level": 22, "exploit": { "code": "salle_echos_heroique", "title": "Échos héroïques" } }
]
```

| Clé | Effet | Bornes |
|---|---|---|
| `health` | vie des créatures attaquables de l'exemplaire, renforts compris | 0,1 à 50 |
| `damage` | dégâts de leurs coups | 0,1 à 50 |
| `xp` | expérience qu'elles donnent | 0 à 50 |
| `timer` | durée des minuteries d'échec | 0,1 à 10 |
| `loot_rolls` | tirages de butin en plus à chaque coffre (mêmes règles de partage) | 0 à 5 |
| `min_level` | niveau pour ouvrir l'exemplaire dans cette difficulté (en dessous : normale) | 0 = aucun |
| `exploit` | exploit débloqué à la réussite dans cette difficulté (le code doit exister en base) | — |

Salle des Échos :

| Difficulté | Niveau | Vie | Dégâts | Expérience | Minuterie de l'arène | Tirages en plus | Exploit |
|---|---|---|---|---|---|---|---|
| normale | — | 100 % | 100 % | 100 % | 10 min | 0 | — |
| héroïque | 22 | 160 % | 135 % | 150 % | 9 min | 1 | Échos héroïques |
| mythique | 25 | 240 % | 180 % | 220 % | 8 min | 2 | Échos mythiques |

Entre shards, la difficulté voyage dans l'identifiant du modèle (`salle_echos@heroic`) : le relais du master et
le format des messages ne changent pas.

## 8. Fichiers, réseau, tests

| Élément | Où |
|---|---|
| Moteur d'opération (pur) | `src/shardd/gameplay/operation/OperationRuntime.{h,cpp}` |
| Branchement sur le shard | `src/shardd/app/ServerAppOperations.cpp` |
| Données | `game/data/operations/operations.json` (shard seul : jamais livré au joueur) |
| Étape de quête `operation` | `src/shardd/gameplay/quest/QuestRuntime.{h,cpp}` |
| Difficultés, exemplaire partagé | `src/shardd/world/InstanceDirectory.{h,cpp}`, `src/shardd/app/ServerAppInstances.cpp` |
| Lice du reliquaire | `tools/world_gen/lib/OracleTrials.cpp` |

Réseau : **aucun message nouveau**, version de protocole inchangée. La touche E sur l'objet, `/poser` et
`/difficulte` passent par la cible de dialogue existante (`operation:…`, `difficulty:…`) ; le suivi de
l'opération réemploie le décompte de donjon.

| Test | Couvre |
|---|---|
| `operation_runtime_tests` | lecture du fichier, inscription, objet unique, port limité, reprise différée, retour au repos, trois buts, plusieurs réussites, durée, repos puis nouvelle tenue |
| `instance_directory_tests` | difficultés (lecture, bornes, ouverture, minuterie), identifiant transporté, exemplaire partagé |
| `quest_runtime_tests` | étape `operation` : crédit, échec, mission d'un autre |
| `world_gen_tests` | lice (aire, cairns à 170 m, repères), cibles des quêtes `epreuve_*` |
| `build-linux` | points de la lice dans la carte générée, repères des missions, chaque point cité par `operations.json` existe |

Déploiement : serveurs et client (migrations 0134 et 0135, carte régénérée, `operations.json`).

## 9. Limites

- Une opération se tient dans le monde persistant. Elle ne se joue pas encore dans un exemplaire de donjon :
  le Tertre des Rois Noyés attend sa carte.
- Le porteur n'est pas ralenti et rien ne le signale au-dessus de lui : les autres le savent par les messages et
  par le suivi.
- Une seule tenue à la fois par opération ; ses participants sont ceux qui sont passés dans l'aire pendant la tenue.
- Un participant déconnecté au moment de l'issue garde sa quête ouverte pour la tenue suivante.
- Un joueur qui arrive dans l'aire après que sa mission a été jouée (réussie ou manquée) ne prend pas part à cette
  tenue : sa quête reste ouverte pour la suivante.
- La difficulté choisie vaut pour la session : elle revient à normale à la reconnexion.
- Les coefficients de difficulté touchent la vie, les coups et l'expérience des créatures ; ils ne changent pas
  les mécaniques d'une rencontre (phases, incantations).
- Aucun de ces deux lots n'a été joué : seuls les modules purs et le générateur sont testés.
