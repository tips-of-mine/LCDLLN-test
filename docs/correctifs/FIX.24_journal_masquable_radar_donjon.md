# FIX.24 — Journal de quêtes masquable, radar vers l'entrée d'un donjon

Origine : retours du propriétaire du 12/12/2026, après FIX.23 (captures en jeu).

## 1. Le journal de quêtes ne se masquait pas

Le journal n'avait que la flèche de repli de sa barre de titre, que le joueur n'a pas réussi à
utiliser pour le masquer. Il se masque maintenant de trois façons :

- la **croix** de sa barre de titre ;
- la touche **L** (hors hôtel des ventes, où L met en vente l'objet survolé) ;
- le menu **Panneaux → Journal de quêtes (L)**, qui le rouvre aussi.

Le suivi des quêtes et le radar restent affichés journal masqué.

## 2. Rien sur le radar pour « L'Épreuve des Échos »

L'objectif (abattre le Gardien des Échos) est dans la salle des Échos, une **carte instanciée** :
sur la carte du monde, aucun point ne correspond à cette créature, donc pas de guidage.

- Générateur : `quest_poi.json` reçoit `entry:<quête>` = position du **vortex** de l'entrée de
  chaque quête de donjon ou de raid (hors arches de voyage et hors vortex commandés par un
  mécanisme, qui restent cachés).
- Client : un objectif restant sans aucun point sur la carte courante → guidage vers l'entrée
  (« ! » or, arc et distance comme les autres cibles). Dans la salle, le Gardien répliqué
  prime sur l'entrée.

## Fichiers

- `src/client/render/QuestImGuiRenderer.{h,cpp}`, `src/client/app/EngineUpdateUi.cpp`
- `src/client/quest/QuestUi.cpp`, `src/client/quest/QuestUiRadarTests.cpp`
- `tools/world_gen/lib/Output.cpp`

## Tests

| Test | Ajout |
|---|---|
| `quest_ui_radar_tests` | objectif hors carte → guide vers l'entrée (250 m) ; créature répliquée → elle prime sur l'entrée |

## Déploiement

Client et monde régénéré par la CI (`quest_poi.json`). Pas de serveur à redéployer.
