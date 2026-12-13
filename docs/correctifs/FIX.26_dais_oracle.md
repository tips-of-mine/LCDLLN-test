# FIX.26 — Dais de la salle de l'Oracle (playtest ORA-17)

Origine : carnet de playtest du 13/12/2026 (Claude aux commandes du client, sur le poste du
propriétaire), visite de la salle de l'Oracle. Demande du propriétaire du même jour, avec le
tome 1 (p.3 case 1, p.4 cases 1-4, p.5 case 1) : rayon de 50 m, grand trou central, « juste
une petite fumée » (la grande colonne de la BD est l'Oracle qui sort), téléportation à déplacer.

| Constat | Cause | Correction |
|---|---|---|
| ORA-17 — dais infranchissable | `Oracle_Hall_Dais` posé `kSolid` avec un cylindre de collision de 13 m : un mur, quelle que soit la hauteur des marches (gradins de 0,5 m, au-delà de la marche franchissable de 0,3 m) | 24 secteurs `Oracle_Hall_Dais_Sector` posés en pièces (`kSolid \| kPiece`) ; collision = 4 boîtes **marchables** par secteur (`building_pieces.json`, `oracle_hall_dais_sector`) ; dessus à 0,25 m au-dessus du dallage |
| Dais trop petit, sans trou | Dais de 26 m à trois gradins, au fond d'un bassin de 100 m | Dais de 100 m (couvre le bassin), trou central de 20 m, puits de 6 m (jusqu'au fond du bassin) |
| Colonne de lumière | Décor permanent `Oracle_Light_Pillar` (30 m) | Retiré ; petite fumée `Oracle_Hole_Smoke` (≈ 8 m au-dessus du dais) qui monte du fond du puits |
| `/tp oracle` au centre | L'annuaire des lieux du shard téléporte au centre de la ville (= centre du rocher) | Champs `tp_x` / `tp_z` dans `places.json` pour le Camp de l'Oracle (`OracleHallArrival` : dallage, 62 m du centre sur l'axe de la porte SO) ; `GmPlace::TeleportX/Z` |

## 1. Dais en secteurs

- **Pourquoi des secteurs** : les boîtes du catalogue de collision sont exprimées dans le repère
  de la pièce, sans rotation propre. Un disque percé ne se couvre pas avec des boîtes alignées ;
  24 instances tournées d'un secteur de 15° le couvrent (4 boîtes radiales par secteur, de 10 à
  50 m, qui se recouvrent aux bords).
- **Repère du mesh** : origine au **dessus** du dais, au **centre du disque** (pas du secteur) ;
  secteur centré sur +X ; point le plus bas = fond du puits (−6,25 m). Clé de registre
  `keep_origin` (nouvelle) : `build_decor.py` ne recentre pas, `validate_decor.py` cote
  l'étendue verticale et ne contrôle ni base au sol ni centrage.
- **Matériaux** : `Stone_Oracle` (couronne, margelle, puits) ; `Floor_Oracle_Dais` (nouvelle
  texture 2048², UV d'un secteur : u = angle, v = rayon de 11,2 à 42 m ; émissif 0,25).
- **Joints** : au LOD0, dalles séparées par des joints de 0,15 m, 6 cm plus bas ; LOD1-2 plats.

## 2. Trou gardé

- La fumée est posée `kSolid` avec un cylindre de **10,5 m** de rayon, du fond du puits à son
  sommet : on ne peut ni tomber dans le trou, ni sauter par-dessus. Elle garde le tirage
  aléatoire de l'ancienne colonne (ordre des tirages suivants inchangé).
- Le terrain n'est pas modifié : le bassin de 6 m reste sous le dais (fond visible dans le trou).

## 3. Téléportation

- `tools/world_gen` : `OracleHallArrival(centre)` ; `places.json` / `secret_places.json`
  écrivent `tp_x`, `tp_z` pour une ville de mise en page `oracle` (champs absents ailleurs).
- `shardd` : `GmPlaceDirectory` lit `tp_x` / `tp_z` (les deux, finis) ; `/tp <lieu>` pose sur
  ce point ; `/places` affiche toujours le centre du lieu.

## 4. Hors périmètre (constats restants)

ORA-18 (colonne de brume en boîte : résolu par le retrait de la colonne), ORA-19 (sol de la
salle en terrain de désert), ORA-12 (lieu « L'Oracle » affiché en 0, 0) : non traités ici.

## Tests

- `world_gen_tests` : 24 secteurs marchables, dessus à 0,25 m du dallage ; fumée solide de
  10 à 11 m ; arrivée des téléportations sur le dallage, hors du dais.
- `gm_place_directory_tests` : arrivée lue, arrivée incomplète ignorée, lieux sans arrivée.
- `validate_decor.py` : 0 écart.
