# FIX.35 — Retours du playtest du 23/12/2026

Origine : session de jeu du 23/12/2026 (18:45–19:07), carnet `claude/playtest.md` du Project. Préfixes : FEY (Feyhin),
MAG (Magistrya), ORA (Oracle), RND (rendu).

| Constat | Cause | Correction |
|---|---|---|
| FEY-16 — Deux ponts côte à côte à Feyhin ; FEY-17 — tablier peut-être sans collision ; FEY-19 — remblai de sable en dents de scie | Un seul pont était généré, mais son tablier descend de 20 m alors que toutes ses arches étaient posées à la hauteur du milieu et ses piles, trop basses, se lisaient comme un second tablier en larges marches. Les marches du tablier (32 cm) dépassaient le pas franchissable (30 cm). Côté ville la route s'arrêtait dans le vide, côté campagne elle montait sur un remblai de 30 m. | **Viaduc d'un seul tenant** (356 m) du bord du plateau à la campagne (`Road::viaduct`, `MarkViaducts`, `BuildViaduct` dans `Roads.cpp`) : arches calées sous leur travée, piles empilées du sol au tablier, une dalle tous les mètres en pente (marches de 22 cm au plus), sol laissé naturel dessous. |
| MAG-10 — Anneau de sable entre la tour et la galerie | Les façades du bas sont en retrait sur le pied de l'aiguille ; la galerie ne commençait qu'à ce pied. | Planches prolongées jusqu'au nu de chaque façade et, dans les cages, jusqu'au pied de l'escalier ; socle abaissé de 6 cm dessous. |
| ORA-57 — Salle de l'Oracle presque noire à 22 h | Le plafond d'exposition de nuit (0,8) s'appliquait dans la salle, et son ambiance n'était qu'une fraction du ciel, donc nulle la nuit. | Lueur propre aux salles closes, indépendante de l'heure (`lighting.frag`, plancher), plafond d'intérieur (1,6) de jour comme de nuit, éblouissement passager en entrant de nuit (`InteriorEyeAdaptation.h`). S'applique aussi à la salle des Échos ; pas au gouffre ni aux sous-bois. |
| RND-07 — Ponts affichés par morceaux puis disparus vers 100 m | Pièces de pont en classe de distance moyenne, sans version lointaine. | Ponts de pierre à la distance du bâti, puis leurs pièces au niveau de détail le plus léger jusqu'au plan lointain (`FarProxyRules.h`, forme `Self`). |
| RND-08 — Fentes bleutées dans le relief ; FEY-18 — losanges | Chaque patch de terrain fondait ses bords selon son propre niveau de détail, vers le sommet voisin au lieu du point à son aplomb. | Niveau effectif continu, partagé sur les bords ; surface grossière interpolée dans ses triangles (`TerrainLodMorph.h`, `terrain.vert`). |
| RND-09 — Le relief s'arrête et laisse voir une mer | En altitude, la fin de la brume dépassait la distance de dessin du relief ; l'eau n'avait pas de brume. | Fin de la brume bornée au bord du relief (`AerialFogRange.h`) ; en altitude (à partir de 60 m, plein effet à 200 m) l'eau et le bas du ciel prennent la même brume. Au sol, l'horizon de la mer est inchangé. |

Non traités (carnet) : FEY-20, MAG-11, MAG-12, ORA-58 à 60, HUD-20, TXT-10, RND-10, image délavée au sol de jour.

À vérifier au prochain playtest :

- traversée à pied du viaduc de Feyhin dans les deux sens ;
- vue depuis le sommet de Magistrya, des Neuf Pics et en vol ;
- salle de l'Oracle à 22 h (réglages : `roomGlow` dans `lighting.frag`, `exposure.interior_max`) ;
- fluidité à Magistrya et à Feyhin (pièces de pont lointaines en plus).

## Déploiement

Master (migration 0159), shard et client en lock-step ; monde régénéré (N008_E007, N003_W003 et les cellules à pont
de pierre). Pas de changement de protocole ni de `config.json`.

## Vérification

- Générateur compilé localement, `WorldGenTests` avec de nouveaux contrôles FEY-16, FEY-17, FEY-19 et MAG-10.
- Nouveaux tests `terrain_lod_morph_tests` et `aerial_fog_range_tests` ; `far_proxy_rules_tests` complété.
- Shaders modifiés compilés avec glslangValidator. Rendu non vu à l'écran : à juger en jeu.
