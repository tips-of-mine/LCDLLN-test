# FIX.29 — Playtest du 19/12/2026 (personnages claude19122026v1 et v3)

Origine : sessions de jeu du 19/12/2026 (builds PR #1249 puis PR #1250), carnet `claude/playtest.md`
du Project. Le propriétaire a validé une PR groupée (9 points + titres des PNJ) ; pas de racheteur
ajouté pour le butin (ECO-10 : décision du propriétaire, plus tard).

| Constat | Correction |
|---|---|
| QST-10 — 4 sangliers pour une quête qui en demande 10 | `Population.cpp` : chaque ville de départ humaine (hors hameau importé) reçoit, dans une même zone à l'est (250 à 450 m, ±30°, à l'opposé des loups), 2 ou 3 groupes de 8 à 12 sangliers (`quete_<ville>_sangliers_N`, tirage déterministe par ville), réapparition 60 s. Orhendal : groupes de 9 et 12 à ≈ 250 m. Test `WorldGenTests` (case N005_W011). |
| QST-09 — mini-carte « 28 444 m » au village | Conséquence de QST-10 : les spawners `quete_` alimentent `quest_poi.json` (guidage vers le plus proche) ; seuls les sangliers du hameau importé (28 km) en portaient. |
| HUD-08 — PV max du HUD (191) ≠ fiche F1 (233) au niveau 4 | Le HUD des PV n'est alimenté que par les CombatEvent : un passage de niveau hors combat (rendu de quête) laissait l'ancien maximum. Nouveau `ServerApp::SendPlayerHealthSync` (CombatEvent de synchronisation, déjà utilisé par la régénération) envoyé au passage de niveau et à chaque changement d'équipement. |
| LHY-02 — `/tp lhynn` arrive encore dans une maison | La recherche de sol libre de la PR #1249 tournait dans les sorties globales, APRÈS la libération de la grille d'occupation et du relief de chaque case : elle ne voyait plus les maisons. Calcul déplacé dans la case (`ComputeFreeArrivals`, `World::freeArrivals`), 3 m dégagés autour du point ; `CityTeleportArrival` regroupe les points bruts. Lhynn : arrivée déplacée de 24 m. |
| ORA-40 — feux du camp de l'Oracle invisibles la nuit | Flammes dessinées jusqu'à 400 m (150 m auparavant : l'anneau de bûchers autour du rocher n'apparaissait presque jamais), plus hautes (2,4 m) et plus lumineuses ; lumière des bûchers 14 m / intensité 2,5 (`Oracle.cpp`). |
| Fontaines d'Altenberg sans eau visible | `transmissive.frag` (eau calme) : clarté plafonnée à 35 % (60 %), teinte plus claire et plus bleue éclairée comme une surface, reflet minimal 22 % (10 %). |
| ECO-09 — aucun message pour une potion à PV pleins, case « PE » | Raison affichée à l'écran et dans le chat (« Système ») ; avant le premier coup reçu (PV max du HUD à 0), la feuille pleine compte comme PV pleins. La case de ceinture montre l'icône peinte de l'objet (initiales en repli). |
| HUD-17 — libellés coupés dans Options › Contrôles, « Retour éch » | Colonne des boutons « Modifier » calée sur le libellé le plus long ; largeur des boutons du bas calée sur le plus long libellé. |
| Carte du monde décentrée | Recentrée à chaque ouverture (`ImGuiCond_Appearing`) : la position gardée dans `imgui.ini` venait d'une autre résolution. |
| Titres des PNJ (demande du propriétaire, captures du 19/12) | « Marn - Doyen d'Orhendal » → nom sur la première ligne, titre plus petit sur la seconde ; idem pour les PNJ d'ambiance (rôle). |

## Non traité dans cette PR

- Joints des pavés d'Altenberg couleur sable : c'est le sol du terrain entre les pavés (couche
  « terre battue » des rues, rendu sableux) — même sujet que le sol des villes (ORH-10, ALT-01),
  à traiter avec la texture du terrain.
- ECO-10 (racheteur du butin à Orhendal) : pas de racheteur ajouté pour le moment (décision du propriétaire).

## Vérification

- XP par sanglier : 12 (barème de la PR #1250, sanglier de niveau 2), confirmé en jeu (48 XP pour 4).
- Générateur compilé et sondé localement (Orhendal, Lhynn) ; `WorldGenTests` relancé.

Déploiement : master + shard + client en lock-step, monde régénéré (sangliers, arrivées `/tp`,
feux), migration 0152 de la roadmap.
