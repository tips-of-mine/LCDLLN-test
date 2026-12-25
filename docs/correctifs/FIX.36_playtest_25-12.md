# FIX.36 — Retours du playtest du 25/12/2026

Origine : session de jeu du 25/12/2026 (19:34–20:06), carnet `claude/playtest.md` du Project, comparaison avec la BD.
Décisions du propriétaire du 25/12/2026 : dais de l'Oracle au plus près de la BD sans être trop clair ; ardoise bleue à
Feyhin seulement ; un petit chef par harde, qui compte parmi les sangliers à abattre ; contrée de Feyhin et de Kendrhir
nommée « Les Marches ». Lore v1.0.161 → v1.0.162.

## Lumière et déplacements

| Constat | Cause | Correction |
|---|---|---|
| RND-05, ORH-12 — image délavée de jour | Ambiance du ciel trop forte et trop froide : les ombres prenaient la valeur du plein jour. | Part de jour réduite et réchauffée (`dayFill`, `lighting.frag`). |
| RND-10 — ombres noires après `/settime` 22:00 puis 10:00 | La lune de 22 h est à la place du soleil de 10 h : la lumière active ne « tournait » pas, l'ambiance n'était pas recalculée. | Recalcul au passage jour / nuit (`Engine.cpp`). |
| RND-11 — rouge sombre et étoiles sous l'horizon au couchant | Le ciel était calculé aussi sous l'horizon. | Plancher de couleur au couchant, pas d'étoiles sous l'horizon (`sky.frag`). |
| RND-09 — le relief finit en bord net | La fin de la brume ne tenait pas compte de la terre qui manque autour de la caméra. | Part de terre mesurée deux fois par seconde autour de la caméra (`LandShareAroundCamera`, `AerialFogRange.h`) : la brume se resserre au-dessus des terres. |
| CTL-10, AVA-03 — nage et chute alternées à la surface | Même seuil pour entrer dans l'eau et en sortir. | Marge de sortie de 35 cm (`waterExitMarginM`). |
| FX-05 — halo de la potion à partir des cuisses | Effet calé sur le centre du corps. | Halo calé sur la semelle. |
| NPK-04 — pont des Neuf Pics infranchissable à pied | Marches jusqu'à 77 cm sur la rampe. | Rampes de 28 m, une dalle tous les mètres (18 cm au plus), remblai dessous. |
| NPK-05 — pics en surplomb | Pic posé à la hauteur du sommet de sa butte. | Pic posé au point le plus bas sous sa base. |
| NPK-06 — sommet des Neuf Pics immobile | — | Vents autour du monolithe, deux lueurs bleues. |
| MAG-13 — arrivée enfoncée dans le tapis du palais ; FEY-20 — arène et cathédrale, même arrivée | Arrivée au centre du lieu, sans altitude. | Arrivée posée par le constructeur du lieu (`poiArrivals`), altitude `tp_y` dans `places.json`, lue par le shard. |

## Quêtes et combat

| Constat | Correction |
|---|---|
| QST-16 — plus de quête au niveau 1 | Six quêtes à Orhendal : *Des sacs sur le chemin*, *Le chaudron de la place*, *Le vieux mâle* (Marn), *Traces à la lisière*, *La ronde d'Ysmar*, *Fumée froide* (Ysmar Hautvent). Récompenses au barème (`check_quest_rewards.py`). |
| MOB-03 — un petit chef par harde | *Vieux mâle* (archétype 108) : 130 PV, plus grand, meilleur butin, un par harde. Il compte parmi les sangliers à abattre (`behavior.countsAs`). |
| QST-09 — repère à 28 km de Marn | Tous les exemplaires d'un personnage de quête sont écrits dans `quest_poi.json` ; le client prend le plus proche. |
| QST-17 — récompense « Relique » sans fiche | Objet 3001 *Relique du doyen* défini ; objet 6007 *Viande de sanglier*. Icônes dessinées par `tools/asset_pipeline/items/item_icons.py`. |
| QST-18, QST-19 — choix inexistant, texte vague | Dialogue du capitaine et textes de *Sur les traces de l'ancien* réécrits. |
| HUD-23 — bandeau « Quête acceptée » rejoué plus tard | Il s'efface après 8 s. |

## Interface et textes

| Constat | Correction |
|---|---|
| HUD-20 — journal de combat permanent | Le bloc s'éteint 10 s après le dernier coup. |
| HUD-21 — Échap ferme la fenêtre de derrière | Échap ferme la dernière fenêtre ouverte (`WindowOpenOrder.h`). |
| HUD-22 — Combat avancé : noms sous les valeurs, suivi des quêtes caché | Valeurs alignées à droite, nom coupé avant ; la fenêtre s'ouvre à gauche. |
| HUD-10, HUD-24 — Options hors parchemin, textes pâles | Options en parchemin en jeu (`LnTheme::ScopedPalette`) ; encres secondaires plus foncées. |
| CHT-07 — chat bloqué en haut | Bouton « n nouveaux messages » qui ramène en bas. |
| MAP-06 — carte coupée à la première ouverture | Position calculée d'après la taille pleine pendant le déroulé. |
| CMB-07, TXT-10, TXT-11, TXT-12 | Nom de la créature gardé après un déplacement ; « Invincibilité activée » ; textes techniques retirés ; « parler à l'armurier ». |
| MAP-10 — Feyhin annoncée « Forêt elfique » | « Les Marches ». |

## Feyhin et camp de l'Oracle

| Constat | Correction |
|---|---|
| FEY-22 — tuiles orange, enduits pâles | Quatre maisons de pierre grise sous ardoise bleue (`HouseCatalog.h`), `apparence.bati` = `ardoise` (Feyhin seulement). |
| FEY-21 — ville cachée par les arbres | Pas d'arbre sur la couronne ni sur la pente du plateau ; maisons hautes au bord. |
| FEY-25 — arène sans vie | Mâts et bannières sur le bord, un brasero sur deux allumé. Pas de public : aucune foule assise n'existe dans le jeu. |
| ORA-58 — fond de salle en aplat | Les parois et colonnes lointaines étaient remplacées par un bloc uni ; elles gardent leur forme (`FarProxyRules.h`). |
| ORA-59 — toiles grises flottantes | Vraies tentes (`LongTent`, `GreatPavilion`) à la place des pans de toit assemblés. |
| ORA-61 — enlisé dans la dune de l'escalier | Creux du relief élargi de 3 m, deux joues sculptées le long de l'escalier. |
| ORA-62 — camp désert | Pèlerins postés autour des feux des petites places, jour et nuit. |
| ORA-63 — couloir noir la nuit | Torches du couloir. |
| ORA-64 — dallage percé | Relief abaissé sous les paliers ; le socle devient marchable. |
| ORA-65 — bande de sable autour du rocher | Rangs de tentes jusqu'au pied du rocher, passages gardés devant les escaliers. |
| ORA-66 — teinte du dais | Pierre plus claire et plus chaude qu'avant, plus sombre que la case de la BD. |
| MAG-12, LUN-06 — gardes et passants en tas | Départs des rondes répartis sur la place ; à Magistrya, les gardes en trop veillent sur les paliers. |
| VEG-01, ORH-14 — plantes tropicales et fleurs géantes | Espèces retirées du tapis des forêts, trèfles à leur taille (`ForestMask.h`). |

## Reste ouvert

- Demandes séparées (choix du propriétaire) : MAG-14, MAG-15, KEN-01, ORA-41, ORH-10, LUN-01, AVA-02.
- Non traités ici : FEY-19 (côté campagne), FEY-23, RND-12, FEY-24, FEY-26, CMB-08, HUD-25.

## Déploiement

Master (migration 0160), shard et client en lock-step ; monde régénéré. Pas de changement de protocole ni de `config.json`.

## Vérification

- `WorldGenTests` : nouveaux contrôles NPK-04, FEY-20 à 22, ORA-59, ORA-62, ORA-64, ORA-65, MOB-03, QST-16.
- Tests client et shard : `window_open_order_tests` (nouveau), nage, brume, annuaire des lieux, archétypes.
- Camp de l'Oracle : 4 473 → 4 958 objets (+11 %), 90 pèlerins ; fluidité à relever en jeu.
- Shaders compilés avec glslangValidator. Rendu non vu à l'écran : à juger en jeu.
