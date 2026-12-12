# FIX.23 — Journal et suivi des quêtes, guidage du radar, panneau « Quêtes du PNJ »

Origine : retours du propriétaire du 12/12/2026 après FIX.22 (captures en jeu et journal de
session). Choix validés : journal **et** suivi en parchemin et or (maquette validée), radar
« arc lumineux qui change avec la distance + pastille de la cible sur le bord », distance en
mètres, icône de la cible dans le rayon, PNJ de rendu pointé en vert, une seule PR.

## 1. Fenêtre « Quêtes du PNJ » qui s'ouvrait seule

| Constat | Cause | Correction |
|---|---|---|
| Après avoir parlé au veilleur, un petit panneau « Quêtes du PNJ » s'affichait hors de la conversation | Le dialogue s'ouvre à la **portée d'interaction** du PNJ (2,5 m par défaut) mais se fermait au-delà de **1,6 m**. Ouvert à plus de 1,6 m, il se refermait aussitôt ; la liste de quêtes du shard, arrivée après, ouvrait l'ancien panneau de secours. | La rupture de distance part du plus grand de la portée du PNJ et de 1,5 m (`DialogueNpcRef::interactRadiusM`). L'ancien panneau ne sert plus qu'aux PNJ **sans** arbre de dialogue (`m_lastDialogueNpcTargetId`). |

## 2. Journal de quêtes

- Style parchemin et cadre or, palette partagée `LnTheme::Parchment` (dialogue, journal,
  suivi, radar : plus de copie locale des couleurs).
- En-tête « N quêtes en cours » ; lignes avec pastille « ! » (en cours) ou « ? » (à rendre)
  et progression à droite ; liste défilante au-delà de ~38 % de la hauteur.
- Détail défilant : titre, type, minuteur (rouge sous 30 s), récit, objectifs **cochés**,
  « Quête terminée : à rendre », récompenses (modèle, sinon `quest_definitions.json`).
- Abandon : bouton discret, puis « Confirmer : la progression sera perdue » ou « Annuler ».
- Journal vide : « Aucune quête en cours » et un rappel pour en trouver.
- Identifiant de fenêtre `###ln_quest_journal_v2` : la position mémorisée de l'ancien
  journal n'est pas reprise (il réapparaît une fois à sa place par défaut).

## 3. Suivi des quêtes (sous le radar)

- Jusqu'à **3 quêtes** en cours ou à rendre, la quête choisie dans le journal en premier.
- Objectif atteint en vert, quête terminée « À rendre ». Toujours non cliquable.
- Hauteur = contenu : le décompte d'instance se place sous la hauteur réellement dessinée
  (`QuestImGuiRenderer::TrackerHeight`).

## 4. Radar : guidage vers la quête suivie

| Situation | Affichage |
|---|---|
| Cible dans le rayon | icône : « ? » vert (à rendre), « ! » or (parler, atteindre), point rouge (abattre), point or (ramasser) ; halo autour du radar ; distance sous l'icône |
| Cible hors du rayon | **arc lumineux** sur le bord dans sa direction : 12° et 4 px au loin (5 rayons et plus), jusqu'à 40° et 7 px juste au-delà du bord ; **pastille** de la cible sur le bord ; distance en mètres juste à l'intérieur |
| Quête « à rendre » | le PNJ de rendu (`turnIn` de `quest_definitions.json`) est pointé, en vert |
| Créature à abattre hors réplication | repli sur ses points d'apparition connus (`quest_poi.json`) |

- La cible de guidage est le point le plus proche de la quête suivie
  (`QuestUiState::questGuide`).
- Une cible hors rayon est posée sur le **bord du disque** (`WorldToRadarUv`) et non plus
  dans le coin du carré.
- Le retour du 08/07/2026 (« seulement des points, pas de texte ») est levé : le joueur a
  demandé la distance et les icônes le 12/12/2026.

## Fichiers

- `src/client/render/LnTheme.h` (palette `Parchment`), `DialogueImGuiRenderer.cpp` (palette partagée)
- `src/client/render/QuestImGuiRenderer.{h,cpp}` (journal, suivi, radar)
- `src/client/quest/QuestUi.{h,cpp}` (POI : distance, direction, rendu, guide ; bord du disque)
- `src/client/quest/QuestTextCatalog.{h,cpp}` (`TurnInTarget`)
- `src/client/dialogue/DialoguePresenter.{h,cpp}` (`interactRadiusM`)
- `src/client/app/Engine.{h,cpp}`, `EngineUpdateGameplay.cpp`, `EngineUpdateUi.cpp`
- `sql/migrations/0137_roadmap_items_v49.sql` (+ copie `deploy/docker/`)

## Tests

| Test | Ajout |
|---|---|
| `quest_ui_radar_tests` | cible en diagonale posée sur le cercle ; presenter : quête à rendre → guide vert vers le PNJ de rendu (300 m, hors rayon, direction) ; quête en cours → objectif dans le rayon ; plus d'objectif → pas de guide |
| `dialogue_presenter_tests` | rupture de distance alignée sur la portée d'interaction (2,5 m) |
| `quest_text_catalog_tests` | inchangés, verts (récompenses) |

## Déploiement

Client, plus une migration de la feuille de route du portail (`0137`) : redéploiement du
serveur **master** pour l'appliquer. Aucun changement de protocole ni de shard.
