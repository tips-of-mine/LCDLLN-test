# FIX.22 — Personnage assis, plancher transparent, dialogue des PNJ

Origine : retours du propriétaire du 11/12/2026 (captures en jeu et journal de session).
Choix validés : livraison unique client + shard (Q1 a), bassin calé d'après l'animation et
la hauteur d'assise (Q2 a), fenêtre « parchemin et cadre or » avec système de réponses revu
(Q3 a), page de détail avant d'accepter (Q4 a), maquette validée avant intégration (Q5 a).

## 1. Personnage couché au lieu d'assis

| Constat | Cause | Correction |
|---|---|---|
| Sur un banc, le personnage était sur le dos, jambes levées au-dessus de l'assise | Le clip `Sitting_Idle_Loop` (et `Sitting_Talking_Loop`) de la bibliothèque UE5 n'anime pas la rotation du bassin. L'échantillonneur prenait alors la rotation **identité** au lieu de la rotation de repos (≈ 103° autour de X) : tout le corps basculait en arrière. | `AnimationSampler::SamplePose` et `AnimationCrossfade` prennent la **pose de repos** (translation, rotation, échelle) de chaque canal absent. Nouvelle fonction `AnimationSampler::DecomposeTRS`. |
| Bassin à 0,33 m derrière le centre de l'assise et à hauteur fixe | Le siège posait les pieds au centre du meuble, au sol ; la pose assise recule le bassin de 0,32 m et le place à 0,51 m (humain). | Le générateur écrit `seat_height` (dessus de l'assise, mesuré sur le mesh) ; le client calcule la position du bassin de l'avatar dans la pose « Sit » (`Engine::ComputeAvatarSitPelvis`, toutes races) et place les pieds pour que le bassin tombe au-dessus du centre de l'assise, 9 cm au-dessus de la surface (à l'échelle de la race). |

Hauteurs d'assise (lancer de rayon vertical au centre du mesh) : chaise 0,47 m, chaise gothique
0,50 m, fauteuil 0,52 m, banc 0,53 m, trône 0,56 m, tabouret 0,58 m. Sans `seat_height`
(rebord, souche posés par `PlaceSeat`, données anciennes), le placement historique s'applique.

Contrôle mesuré (corps `Male_Ranger`, transformation d'import de `races.json`) : avant, cou à
0,53 m et pieds à 1,26 m (couché) ; après, bassin à 0,51 m, cou à 1,05 m, orteils au sol.

## 2. Herbe visible à travers un plancher

Le fondu des objets placés entre la caméra et le joueur testait la **sphère** englobante de
chaque pièce de bâtiment. Une dalle de plancher de 4 m a une sphère d'environ 3 m : vue de
haut, elle coupait la ligne caméra → tête et devenait transparente (herbe visible), selon
l'angle de la caméra. Le test se fait maintenant contre la **boîte** monde de l'instance
(`OccluderSphere::hasBox`, `CameraOcclusionFade`) : un plancher sous la tête du joueur n'est
plus estompé ; murs et toits entre la caméra et le joueur le sont toujours.

## 3. Dialogue des PNJ

### Suite d'une quête sans fermer la fenêtre (shard)

| Constat (journal du 11/12/2026) | Correction |
|---|---|
| 12:07:12 : `Talk` à la prêtresse → quête « prête à rendre », mais **aucune liste** renvoyée ; « Rendre » n'apparaît qu'au `Talk` suivant | `HandleTalkRequest` valide l'étape « parler à » **avant** de construire la liste du PNJ |
| Après le rendu, la suite (`oracle_echos`) n'était proposée qu'au `Talk` suivant | `HandleTurnInQuest` propose les quêtes débloquées (`RefreshQuestOffers`) et renvoie la liste du PNJ |
| Liste vide jamais envoyée : le client gardait celle d'un PNJ précédent | La liste part aussi vide ; elle est renvoyée après une acceptation |

### Fenêtre et système de réponses (client)

- Style parchemin et cadre or ; largeur proportionnelle à la hauteur d'écran (560 à 780 px),
  hauteur ajustée au contenu.
- Texte du PNJ dans une zone défilante : **barre de défilement verticale** dès que le texte
  dépasse 30 % de la hauteur d'écran.
- Une seule liste numérotée : quêtes d'abord (« ! » nouvelle, « ? » à rendre, « x » grisée
  avec la raison), puis les réponses du dialogue ; « Au revoir » marqué Échap. Touches 1 à 9
  (rangée du haut ou pavé numérique) sur toute la liste, quêtes comprises.
- Une question déjà posée reste disponible mais grisée (« déjà demandé ») ; « Revenir » ne
  l'est jamais.
- Une quête s'ouvre en page de détail : récit, objectifs (journal), récompenses
  (`quest_definitions.json`, affichage seul), puis **1 Accepter / Rendre la quête** ou
  **2 Plus tard** ; Échap revient à la conversation.
- Après acceptation ou rendu : bandeau de confirmation, fenêtre toujours ouverte, liste mise
  à jour par le shard.

Maquette validée : canevas « LCDLLN — fenêtre de dialogue PNJ ».

## Fichiers

- `src/client/render/skinned/AnimationSampler.{h,cpp}`, `AnimationCrossfade.cpp`, `SkinnedMeshLoader.cpp` (commentaire)
- `src/client/app/Engine.h`, `EngineCells.cpp`, `EngineUpdateGameplay.cpp`, `EngineWorld.cpp`, `Engine.cpp`
- `src/client/render/CameraOcclusionFade.{h,cpp}`
- `src/client/render/DialogueImGuiRenderer.{h,cpp}`
- `src/client/quest/QuestTextCatalog.{h,cpp}` (`LoadRewards`, `Reward`)
- `src/shardd/app/ServerApp.h`, `ServerAppChat.cpp`, `ServerAppQuests.cpp`
- `tools/world_gen/lib/WorldGenTypes.h`, `Toolbox.{h,cpp}`, `Output.cpp`
- `docs/world/BOITE_A_OUTILS.md` §7

## Tests

| Test | Ajout |
|---|---|
| `animation_sampler_tests` | canal de rotation absent → rotation de repos ; `DecomposeTRS` aller-retour ; `BoneModelPosition` |
| `camera_occlusion_fade_tests` | plancher sous le joueur : estompé avec la sphère, opaque avec la boîte ; mur traversé / mur à côté |
| `quest_runtime_tests` | chaîne « parler à » : à rendre dès le premier `Talk`, suite proposée après le rendu |
| `quest_text_catalog_tests` | récompenses lues dans `quest_definitions.json` |
| `world_gen_tests` | hauteur d'assise des sièges, aucune pour les lits |

## Déploiement

Client **et** shard : les corrections de quête sont côté shard (artefact Docker à redéployer
avec `install.sh`). Le monde doit être régénéré (CI) pour que les sièges portent `seat_height`.
