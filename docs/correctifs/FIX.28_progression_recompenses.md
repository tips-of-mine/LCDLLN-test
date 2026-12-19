# FIX.28 — Rythme de progression et récompenses (QST-11)

Origine : playtest du 19/12/2026 (personnage claude19122026v1) : niveau 5 atteint en deux ou trois
quêtes. La courbe du jeu suivait bien la feuille « XP & Quêtes » du propriétaire, mais les
récompenses des quêtes étaient des valeurs fixes sans lien avec l'onglet « Quêtes par niveau »
(17 quêtes prévues au niveau 1 pour 6 XP ; « Sangliers en surnombre » donnait 200 XP, soit les
niveaux 1 à 4 d'un coup).

Décisions du propriétaire (19/12/2026) : 1 h à 1 h 30 par niveau ; quêtes manquantes à créer
ensuite (chantier séparé) ; 80 % de l'XP par les quêtes, 20 % par les créatures ; or en bronze aux
petits niveaux, puis en argent, puis en or ; personnages remis à zéro à chaque déploiement ;
barème tenu dans la feuille, onglet « Récompenses » (créé le 19/12/2026).

## 1. Barème

| Élément | Règle |
|---|---|
| Courbe | `character_stats.json` : base 6,185 → **309,25** (×50, même forme, facteur 2,6). 309 XP au niveau 1, 47,7 millions au niveau 99 (entier 32 bits). Le multiplicateur évite les récompenses de 0 ou 1 XP au niveau 1 ; le rythme vient du nombre de quêtes. |
| XP d'une quête | 80 % × XP du niveau × poids ÷ 34,5 × multiplicateur. Poids : principale 3, secondaire 2, ambiance 1 ; 34,5 = poids moyen d'un niveau (750 / 350 / 500 quêtes par classe sur 100 niveaux, identique pour toutes les classes). Multiplicateur : donjon 3, groupe 1,5, journalière 0,5. |
| Niveau d'une quête | `minLevel` renseigné sur chaque quête de niveau 2 et plus : une quête n'est proposée qu'à son niveau. |
| XP d'une créature | 20 % × XP du niveau ÷ 30 victimes × rang. Rang = PV ÷ (40 × niveau + 20), arrondi, borné à 1..10 ; 0,5 pour une petite bête. Repli serveur (`kBaseXpPerMobKill`) : 10 → 2. |
| Or d'une quête (pb) | 13,89 × 1,1406^niveau pour une principale ; secondaire 60 %, ambiance 25 %. Une principale paie 16 pb au niveau 1, 1 pa au niveau 15, 1 po au niveau 50. |
| Prix | Petite potion de soin 100 → **30 pb**, potion de soin moyenne 150 → **45 pb** (5 boutiques) ; revente à 25 % inchangée. |
| Durée visée | environ 16 quêtes par niveau : une quête doit durer 4 à 5 minutes en moyenne, combats compris. |

## 2. Quêtes (avant / après)

| Quête | Niveau | Type | Mult. | XP avant → après | Or (pb) avant → après |
|---|---|---|---|---|---|
| `kill_10_boars` | 1 | principale | ×1 | 200 → 21 | 50 → 16 |
| `hunt_collect_enter` | 1 | secondaire | ×1 | 100 → 14 | 25 → 10 |
| `report_to_guard` | 1 | ambiance | ×1 | 25 → 7 | 5 → 4 |
| `wolf_cull` | 2 | secondaire | ×1 | 150 → 87 | 40 → 11 |
| `spider_silk` | 2 | secondaire | ×1 | 250 → 87 | 60 → 11 |
| `alpha_trophy` | 4 | principale | ×1 | 400 → 791 | 120 → 24 |
| `bandit_menace` | 3 | principale | ×1 | 300 → 374 | 80 → 21 |
| `bandit_leader` | 5 | principale | ×1 | 500 → 1413 | 200 → 27 |
| `stag_offering` | 2 | ambiance | ×1 | 180 → 43 | 50 → 5 |
| `elfes_accueil` | 1 | ambiance | ×1 | 60 → 7 | 10 → 4 |
| `elfes_chasse` | 2 | principale | ×1 | 240 → 130 | 55 → 18 |
| `elfes_epreuve` | 3 | principale | ×1 | 380 → 374 | 110 → 21 |
| `orcs_accueil` | 1 | ambiance | ×1 | 60 → 7 | 10 → 4 |
| `orcs_chasse` | 2 | principale | ×1 | 240 → 130 | 55 → 18 |
| `orcs_epreuve` | 3 | principale | ×1 | 380 → 374 | 110 → 21 |
| `nains_accueil` | 1 | ambiance | ×1 | 60 → 7 | 10 → 4 |
| `nains_chasse` | 2 | principale | ×1 | 240 → 130 | 55 → 18 |
| `nains_epreuve` | 3 | principale | ×1 | 380 → 374 | 110 → 21 |
| `demons_accueil` | 1 | ambiance | ×1 | 60 → 7 | 10 → 4 |
| `demons_chasse` | 2 | principale | ×1 | 240 → 130 | 55 → 18 |
| `demons_epreuve` | 3 | principale | ×1 | 380 → 374 | 110 → 21 |
| `oracle_appel` | 5 | ambiance | ×1 | 400 → 471 | 20 → 7 |
| `oracle_echos` | 18 | principale | ×3 | 2500 → 118449 | 150 → 444 |
| `lune_accueil` | 1 | ambiance | ×1 | 60 → 7 | 10 → 4 |
| `lune_vers` | 3 | principale | ×1 | 260 → 374 | 55 → 21 |
| `lune_mere` | 10 | principale | ×1 | 900 → 8565 | 140 → 52 |
| `lune_incursion` | 14 | principale | ×1,5 | 3200 → 30812 | 220 → 132 |
| `epreuve_reperage` | 6 | secondaire | ×1 | 150 → 1513 | 5 → 19 |
| `epreuve_indices` | 6 | secondaire | ×1 | 220 → 1513 | 8 → 19 |
| `epreuve_reserve` | 6 | secondaire | ×1 | 260 → 1513 | 10 → 19 |
| `epreuve_maitrise` | 7 | principale | ×1 | 400 → 3388 | 25 → 35 |
| `epreuve_course` | 6 | ambiance | ×1 | 200 → 756 | 10 → 8 |
| `epreuve_fosse` | 7 | secondaire | ×1 | 320 → 2259 | 15 → 21 |
| `epreuve_autel` | 8 | principale | ×1,5 | 550 → 7192 | 30 → 60 |
| `epreuve_serment_ombre` | 6 | ambiance | ×1 | 120 → 756 | 5 → 8 |
| `epreuve_serment_lumiere` | 6 | ambiance | ×1 | 120 → 756 | 5 → 8 |
| `epreuve_escorte` | 7 | secondaire | ×1 | 380 → 2259 | 18 → 21 |
| `epreuve_ombre` | 7 | secondaire | ×1 | 420 → 2259 | 20 → 21 |
| `epreuve_reliquaire_aube` | 8 | secondaire | ×0,5 | 520 → 1598 | 30 → 12 |
| `epreuve_reliquaire_crepuscule` | 8 | secondaire | ×0,5 | 520 → 1598 | 30 → 12 |
| `epreuve_reliquaire_veille` | 8 | secondaire | ×0,5 | 520 → 1598 | 30 → 12 |

## 3. Créatures (avant / après)

Archétypes à `xpReward` > 0, plus le Grand ver lunaire (180) et le Garde lunaire (261), cibles de
quêtes qui retombaient sur le repli serveur. Les PNJ (`xpReward` 0) ne rapportent toujours rien.

| Créature | Niveau | PV | XP avant → après |
|---|---|---|---|
| 100 Sanglier des collines | 2 | 60 | 10 → 12 |
| 101 Loup gris | 1 | 40 | 7 → 2 |
| 102 Lapin des prés | 1 | 12 | 2 → 1 |
| 103 Bandit de grand chemin | 4 | 90 | 18 → 76 |
| 104 Sanglier alpha | 5 | 140 | 30 → 135 |
| 105 Araignée des sous-bois | 3 | 70 | 14 → 36 |
| 106 Varek, chef bandit | 6 | 200 | 45 → 217 |
| 107 Cerf des clairières | 2 | 50 | 8 → 12 |
| 121 Dryade déchue | 3 | 95 | 22 → 36 |
| 131 Pillard du clan rival | 3 | 110 | 24 → 36 |
| 140 Rat des galeries | 2 | 45 | 11 → 6 |
| 141 Golem de pierre fêlé | 3 | 140 | 26 → 36 |
| 151 Chien des Cendres | 3 | 105 | 24 → 36 |
| 160 Ours brun | 6 | 260 | 55 → 217 |
| 161 Ogre des collines | 10 | 520 | 120 → 821 |
| 162 Gobelin pillard | 6 | 180 | 50 → 217 |
| 163 Spectre du marais | 9 | 300 | 95 → 624 |
| 164 Élémentaire de braise | 12 | 560 | 150 → 1319 |
| 165 Scorpion géant | 8 | 340 | 80 → 459 |
| 170 Gardien des Échos | 20 | 4200 | 900 → 24880 |
| 171 Écho de cristal | 18 | 520 | 160 → 3784 |
| 172 Écho errant | 18 | 420 | 120 → 3784 |
| 173 Écho résonant | 19 | 480 | 140 → 4355 |
| 174 Archiviste des Échos | 20 | 2200 | 500 → 14928 |
| 175 Porteur de mémoire | 18 | 340 | 90 → 1892 |
| 176 Voix du Chœur fêlé | 19 | 900 | 260 → 4355 |
| 177 Sentinelle de cristal | 19 | 820 | 220 → 4355 |
| 180 Grand ver lunaire | 15 | 3000 | 0 → 11775 |
| 181 Ver des cratères | 3 | 95 | 22 → 36 |
| 182 Ver-mère des cratères | 12 | 1900 | 650 → 5276 |
| 261 Garde lunaire | 14 | 900 | 0 → 3938 |
| 179 Garde de l'enclos | 7 | 240 | 40 → 325 |

## 4. Contrôle

`tools/lore/check_quest_rewards.py` recalcule tout le barème et échoue au moindre écart ; il est
lancé par le workflow « Lore — services des villes », désormais déclenché aussi par
`archetypes.json` et `character_stats.json`. Une nouvelle quête doit être ajoutée à sa table
(type, multiplicateur), comme dans l'onglet « Récompenses ».

## 5. Conséquences connues

- Avec les 41 quêtes actuelles, un personnage plafonne vers les niveaux 2 à 4 selon sa faction :
  accepté par le propriétaire en attendant la création des quêtes manquantes.
- Le rachat du butin (4 à 25 pb) pèse plus que l'or des quêtes au niveau 1 : à revoir avec
  l'économie des niveaux supérieurs (prix des objets par palier).

Déploiement : master + shard + client en lock-step (courbe intégrée au binaire des deux côtés,
migration 0151 de la roadmap).
