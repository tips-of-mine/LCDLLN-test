# FIX.33 — Trois lieux d'après la BD : Feyhin Lokcthat, Magistrya, Mont des Neuf Pics

Origine : session de jeu du 21/12/2026 (18:51–19:06, Hubert en vol), cases de la BD fournies par Hubert, carnet
`claude/playtest.md` du Project (FEY-08 à FEY-11, MAG-06, NPK-01). Réponses de Hubert du 21/12 (19:09–19:20) :
colisée au sommet, tour de 400 m, pont à arches, marais réduit sans bord d'île, tour plantée dans le marais, pas
d'auberge sur pilotis, cathédrale à côté du colisée (ville élargie si besoin), vue d'arrivée traitée maintenant,
exploit renommé « Quatre Cents Mètres de Foi ». Éléments génériques réinterprétés, sans reproduire de case.
Lore v1.0.160 → v1.0.161 (`LORE_BD.md` §16.87).

| Constat | Correction |
|---|---|
| FEY-09 — Feyhin : le colisée hors de la ville, alors que c'est une grande ville avec le colisée au centre (Hubert) | Taille `grande_ville` (lore : services et PNJ de service complétés, bibliothèque et prison comprises ; master : `kind`). Plateforme du sommet élargie à 72 m : **colisée au sommet**, décalé de 28 m d'un côté de l'axe de l'escalier, entrée vers l'escalier, geôles vers le revers ; **cathédrale à côté**, à 44 m de l'autre côté (`Landmarks.cpp`). Butte ronde (`back_factor` 1, plus de ville basse au pied d'une falaise) : rues en arc sur les gradins tout autour du sommet ; rayon de ville 330 m (plafond du master porté à 340 m). Nouvelle clé `river_clearance_m` (550 m) : la rivière des deux lacs garde sa boucle au pied de la butte malgré la ville agrandie. |
| FEY-08 — Feyhin : pas de lac, de pont ni d'îlot comme dans la vue d'arrivée de la BD (Hubert) | La rivière s'étale en lac sous le long pont (élargissement de 120 m sur 360 m au lieu de 60 × 140 m) ; le long pont gagne des travées. Nouvelle clé `islet` des élargissements : **îlot rocheux** en aval du pont (butte émergée, rochers à demi immergés, bloc moussu, chêne). Vue : depuis la route du nord-est, le lac et le pont devant, la ville sur sa butte légèrement à droite. |
| MAG-06 — Magistrya loin de la BD : marais trop grand, bord autour de l'île (Hubert) | Aiguille de **400 m** (rayon 95 m au pied, coupure des cages à 200 m). **Tour dans le marais** : plus de quai de pierre circulaire ; marais peu profond (1,2 m), **îlots de vase**, **roseaux** et saules des marais, ramené à **240 m** ; maisons du bas plantées dans l'eau (soubassement sous la galerie) ; **galerie de bois sur pilotis** de 5 m au pied des façades (accès au pied de chaque cage, garde-corps, pieux d'amarrage, torches) ; débarcadère devant la cage 0 (place, arrivée des téléportations) ; geôles sur un soubassement de pierre, la rue de la galerie passe devant leur façade ; fosse d'eau profonde (4 m) sous le plongeoir : le saut finit dans l'eau. Échoppes réparties en bandes proportionnelles à la hauteur ; l'auberge reste au milieu de la tour. |
| Exploit du plongeoir (« six cents mètres plus bas ») | Renommé **« Quatre Cents Mètres de Foi »**, description corrigée (migration 0156 ; code inchangé). |
| NPK-01 — Mont des Neuf Pics absent (Hubert : « ni lac, ni pont, ni pics ») | Nouveau relief `neuf_pics` (`BuildNeufPics`) : **île hérissée de neuf pics noirs** (aiguilles sur buttes rocheuses, le plus haut à 110 m au-dessus de l'eau) au milieu d'un **lac** de 330 m, pins au pied des pics, **monolithe des Grands Vents** et cercle de pierres dans la clairière centrale, **pont de pierre à arches** depuis la rive (tablier de 6 m, piles, braseros aux deux bouts), rochers et petites aiguilles dans l'eau. La rivière d'Askhvir naît au bord du lac. `/tp neuf pics` arrive dans la clairière. |

Non traités (questions ouvertes, `LORE_BD.md` §17) :

- FEY-10, la grotte de la Porte des enfers II, reste à trancher.
- Pas de variante noire des aiguilles Rock_Spire : les aiguilles sont grises.
- Aucun chemin ne mène encore au pont des Neuf Pics.
- MAP-09 : densité générale du couvert.

À surveiller au playtest : Feyhin compte environ 1 330 bâtiments (450 pour Lhynn), donc la fluidité dans la ville est à contrôler.

## Déploiement

Master (migrations 0156 et 0157), shard et client en lock-step ; monde régénéré (cellules N008_E007, N003_W003,
N007_E005 et voisines : relief et lacs).

## Vérification

- Générateur compilé localement ; `WorldGenTests` complet (nouveau `TestMontNeufPicsNPK01`, contrôles Magistrya et Feyhin
  mis à jour).
- Lore : `generate_city_services.py --check`, `validate_city_services.py`, `sync_services.py --check`,
  `sync_positions.py --check`, `check_references.py`.
