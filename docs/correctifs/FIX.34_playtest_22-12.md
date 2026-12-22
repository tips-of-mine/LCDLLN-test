# FIX.34 — Retours du playtest du 22/12/2026

Origine : session de jeu du 22/12/2026 (17:40–18:10), carnet `claude/playtest.md` du Project, retours de Hubert
du 22/12 (18:16–18:19) : journal du client (coups à 0 dégât), captures (panneau, camp et salle de l'Oracle) et
dessin en coupe de Feyhin (« ce que j'ai vu / ce que je dois voir »). Préfixes : CBT (combat), UI, ORA (Oracle),
NPK (Neuf Pics), FEY (Feyhin), MAG (Magistrya), FX (effets), RND (rendu), PAN (panneaux).

| Constat | Correction |
|---|---|
| CBT-01 — « Je n'arrivais plus à attaquer » : 171 coups sur 231 à 0 dégât (journal) | L'épée rouillée (+2 en précision) rendait la précision de la mêlée « applicable » : 0 (non applicable) + 2 = 2 % de touche au lieu de la touche pleine. Le bonus de précision d'un équipement ne s'applique plus qu'à une précision applicable (> 0), donc aux classes à distance (`AddEquipmentAccuracy`, test). |
| UI-21 — Lettre « N » ajoutée sur la mini-carte | Retirée : la boussole indique le nord. |
| PAN-03 — Panneau affiché comme une cellule dans les airs | Chaque destination est une planche de bois taillée en flèche (pointe vers la destination), avec veines, clous côté poteau, lettres gravées et ombre portée. |
| ORA-46 — Camp de l'Oracle : de loin, les tentes deviennent des croix | La version lointaine (`_BB`, deux plans croisés) des dix tentes est remplacée par leur LOD2, qui garde la vraie forme pour quelques triangles. Nouvelle option `"billboard": "lod2"` de l'atelier décors. |
| ORA-47 — Salle de l'Oracle : fond trop clair vu du seuil, pas d'adaptation de l'œil | Le soleil et le ciel sont éteints **au pixel** dans la zone d'ambiance (`lighting.frag`) : vue du seuil, la salle est sombre, et de l'intérieur le dehors reste au soleil. Adaptation de l'œil : l'exposition remonte plus lentement qu'elle ne descend (`exposure.speed_dark` 0,4) et le plafond dans la salle passe au plafond « intérieur » (`exposure.interior_max` 1,6). De jour, on entre dans une salle sombre qui s'éclaircit ; de nuit, la salle éclairée éblouit puis s'adoucit. |
| NPK-02 — Pics du cercle extérieur pas assez gros, grès orangé au lieu de noir | Neuf massifs de **basalte noir** (texture `Rock_Basalt`, aiguilles `Rock_Spire_Basalt_2/3`) : aiguille principale à la hauteur du pic, trois aiguilles secondaires serrées autour, socle de 34 m (+26 m). |
| NPK-03 — Pic central trop petit, il faut un escalier jusqu'à l'autel au sommet | **Pic central** : butte de 42 m au-dessus de la clairière, monolithe des Grands Vents, autel et cercle de sept pierres au sommet, braseros en haut des marches, aiguilles de basalte sur ses flancs ; **escalier taillé** (pente de 31°, volées de rue) vers le pont. `/tp neuf pics` arrive au pied de l'escalier. Le pont à arches existe (303 dalles, 19 piles), au sud-sud-ouest. |
| FEY-12 — Feyhin en gradins (colisée et cathédrale au sommet, maisons étagées) au lieu d'un plateau ; falaise verticale à facettes | Nouveau mode `plateau` des acropoles : **toute la ville au même niveau** sur un plateau plat (rayon 226 m, surélevé de 20 m), **pente raide seulement sur les bords** (60 m), raccordée à la berge de la rivière ; pente plafonnée à 60° autour du plateau et gros rochers sur les parties raides (plus de paroi verticale) ; plus de gradins ni d'escalier. Colisée et cathédrale sur le plateau, **écartés de 140 m, des maisons entre eux**. **Maisons mitoyennes** en rangées continues le long de rues en anneau (environ 1 180 bâtiments, 86 % mitoyens). Routes de la ville au niveau du plateau ; le raccord de la Porte 2 n'entame plus le plateau. |
| FEY-13 — Pas d'eau sous le long pont | Dans l'élargissement, la berge d'un point plus étroit relevait le lit déjà creusé (fond 30 cm au-dessus de l'eau). Berges relevées après tous les lits, hors des lits ; un lit qui coule au niveau de la mer loin de la côte n'est plus comblé (et ne fait pas apparaître de mer). |
| FEY-15 — Deux ponts l'un au-dessus de l'autre | Un chemin local qui franchit la rivière à moins de 150 m d'un pont de route n'a plus de passerelle à lui. |
| MAG-07 — `/tp magistrya` arrive sous le débarcadère, dans l'eau | Soubassement de pierre sous les planches du débarcadère, à fleur du plancher : l'arrivée est sur le débarcadère. |
| MAG-08 — Liseré de sable au pied de la tour | La roche passe sous l'eau dès le pied des façades (y compris l'interpolation de la heightmap sous les façades). |
| MAG-09 — Marais en lagon (turquoise, plages claires, écume, roseaux invisibles) | Eau de marais sombre vert-brun et sans écume (lac de turbidité 0,9, `water.frag`), îlots herbeux 45 cm au-dessus de l'eau, roseaux visibles à moyenne distance. |
| FX-04 — Halo de soin à peine visible | Halo de 2 s plus large et plus haut, troisième nappe au pied, lueur verte autour du personnage (sol et corps). |
| RND-06 — Forte brume blanche, surtout en vol | Densité plafonnée à 0,6 / (fin − début du fondu) (`world.fog.density_cap`), filet d'opacité limité aux 40 derniers pourcents du fondu (il voilait déjà 50 % à mi-distance), brume moins blanche. |

Non traités :

- FEY-10 (grotte de la Porte des enfers II) reste à trancher.
- Pas de chemin vers le pont des Neuf Pics.
- Le chemin local qui passait par la passerelle sous le long pont de Feyhin entre maintenant dans la rivière (à gué) ; le pont de la route est à côté.
- MAP-09 : densité générale du couvert.

À vérifier au prochain playtest :

- ceintures 4 → 6 → 8 cases devant un marchand ;
- saut du plongeoir ;
- « +XX PV » de la potion ;
- fluidité dans Feyhin (≈ 1 180 bâtiments).

## Déploiement

Master (migration 0158), shard et client en lock-step ; monde régénéré (cellules N008_E007, N003_W003, N007_E005 et
voisines : relief, lacs, rivières, routes). `config.json` : nouvelles clés `exposure.interior_max` et
`exposure.speed_dark` (valeurs par défaut dans le code si un ancien fichier est installé).

## Vérification

- Générateur compilé localement ; tests Feyhin (FEY-12, FEY-13, FEY-15), Magistrya (MAG-07, MAG-08, MAG-09) et Neuf
  Pics (NPK-02, NPK-03) ; `WorldGenTests` complet.
- `CharacterStatsEngineTests` (CBT-01) ; shaders `lighting.frag` et `water.frag` compilés (glslangValidator).
- Atelier décors : `validate_decor.py`, catalogue des props régénéré.
