# FIX.31 — Playtest du 20/12/2026 au soir (personnage claude20122026v2)

Origine : session de jeu du 20/12/2026, 18:24–18:58 (build PR #1252), carnet `claude/playtest.md`
du Project, constats de Hubert et les miens. Hubert a validé toute la liste (19:00) ; pour les
deux points à trancher, les propositions faites ont été retenues (entraide à 8 m, 3 renforts au
plus ; image délavée traitée dans cette PR).

| Constat | Correction |
|---|---|
| LUM-03 — rayon des torches trop faible (Hubert) | `Lighting.cpp` : torches de façade et d'abords 15 m / intensité 7 (avant 8 m / 1,6), braseros 20 m / 11 (11 m / 1,9), feu du chaudron 13 m / 6 (7 m / 1,5), lanterne de poteau 9 m / 5 (7 m / 1,5). L'atténuation du shader (1 − (d/r)⁴)² / (d² + 1) éteignait les anciennes torches au-delà de 3 m. |
| PAN-02 — planches sans nom, étiquettes qui flottent | Deux décors neufs (Blender) : `Signpost_Pole_1` (poteau nu) et `Signpost_Arrow_1` (une planche fléchée). Chaque `Signpost_1` devient un poteau qui porte **une planche par destination nommée**, tournée vers elle, étagée de 2,25 m vers le bas (0,30 m par rang) ; un poteau sans destination garde sa lanterne (lampadaire). Le client ancre le nom au milieu de sa planche. |
| PAN-03 — lanterne du poteau terne | Vitre ambrée de `Lantern_Globe_1` émissive (0,45) : la lanterne luit. Nouvelle clé `emissive` des fiches de `decor_specs.json` (texture → intensité, pour ce seul objet : fioles et vitraux inchangés). |
| ORA-50 — pavillons verts et bleus (Hubert) | `Tent_Round_Green_1` et `Tent_Round_Blue_1` : le pavillon rond du blanc rayé de rouge, en toile verte unie et bleue unie (`cloth` de la fiche). Un pavillon sur trois est rond : blanc rayé, vert, bleu ou blanc pointu. |
| ORA-52 — tentes plus grandes (Hubert) | Tentes de pèlerins ×1,5, pavillons ronds ×1,8. |
| ORA-51 — tentes serrées, ruelles et culs-de-sac (Hubert) | Rangs de 11,4 m posés bout à bout le long de chaque anneau (0,35 m entre deux tentes : la capsule de 0,6 m ne passe pas) ; boîtes de collision couvrant toute la toile (`building_pieces.json`, pèlerins 4, 5 et longue ajoutées). 14 ruelles d'environ 1,5 m serpentent du chemin de ronde à l'allée puis jusqu'au bord du camp, chacune avec une petite place et deux branches (45 % finissent sur une place, les autres en cul-de-sac). Places : feu allumé la nuit, mât à fanion ou bannière, bagages ; les pèlerins y ont leurs points d'attache. Tirages des tentes sur une graine à part. |
| ORA-49 — prêtresse sur le dais (Hubert : « à côté d'une des colonnes ») | Au pied de la colonne de la couronne la plus proche de l'axe de la grande porte (57,4 m du centre), sur le dallage, tournée vers le puits. |
| ORA-48 — marchand qui errait dans la salle de l'Oracle | Sans boucle de place, le « soir sur la place » d'un PNJ visait le centre du lieu (le centre du rocher). Repli : le parvis (départ joueur), puis un nœud du graphe des rues, jamais le centre d'un lieu à plan propre. |
| MOB-02 — harde mortelle pour un niveau 1 | Entraide à 8 m (au lieu de 15 m) et 3 renforts au plus par joueur (les plus proches) ; ceux qui le combattent déjà dans les 30 m comptent dans la limite. |
| QST-14 — rien dans le chat à la remise d'une quête | « Quête terminée : <titre> (+XX XP · +YY pb) » quand une quête vue en cours ou prête passe à « terminée » (rien à la synchro de connexion). |
| CTL-09 — Échap juste après la fermeture du chat ouvre la Pause | Un Échap dans les 0,5 s qui suivent la perte du clavier par le chat est ignoré. |
| FX-02 — effet de la potion pas vert, qui part des genoux (Hubert) | La position du contrôleur est celle des pieds : l'ancien « − 0,9 m » enterrait la flamme, qui montait ensuite. Nouveau mode 4 de `vortex.frag` : halo de soin entièrement teinté (plus de cœur blanc), posé au sol, 2,3 m de haut, filets et étincelles qui montent ; deux plans (devant et derrière le personnage). « +XX PV » au-dessus de la tête (2,2 m) au lieu de la poitrine. |
| MAP-08 — Pêcherie d'Altenberg loin de l'eau | Les pêcheries de côte (pas celles « de la rivière ») suivent la règle MAP-07 : amenées sur la côte franche la plus proche ; faute de rivage bas (côte à pic d'Altenberg, 85 m au-dessus d'une mer de 2 à 6 m de fond), au bord du plateau au-dessus de l'eau (130 m au plus, 1 m de fond). Pêcherie d'Altenberg : ≈ 1,9 km au nord-est, au-dessus d'une anse ; quatre autres pêcheries recalées. |
| `/tp` dans le chaudron d'un camp | `places.json` : un camp ou un sanctuaire porte `tp_x` / `tp_z` à 13 m à l'est de son centre (hors de l'emprise de son décor). |
| MER-05 — mer turquoise façon lagon, vue des falaises | `water.frag` : Fresnel de Schlick exact sur la mer (F0 = 0,02, puissance 5) ; bleu du large un peu plus sombre et moins vert. |
| MER-06 — horizon coupé net | `sky.frag` : le lointain sous l'horizon prend la teinte de la mer lointaine (≈ 50-60 % de l'horizon, bleutée) au lieu d'un gris-blanc à 90 % ; transition resserrée. |
| RND-03 — bande jaune au ciel, image délavée | `DayNightCycle.cpp` : les couleurs d'aube (horizon orangé) ne couvrent plus que la dernière heure avant le coucher (élévation 0,1 → 0,5 au lieu de 0,2 → 1,0 : encore 37 % d'orangé à 15 h). Look AgX un peu plus contrasté (1,2) et saturé (1,3) (`config.json`, défauts du code). |
| FAL-02 — falaises en V lisse, sommet arrondi, sable contre la paroi | `Terrain.cpp` : profil de paroi à éboulis au pied et arête nette au bord (plus de S symétrique), tracé de la paroi déformé (anses et éperons de 10-15 m, redents de 3-4 m), hauteur ±4 % sur 300 m. Nouvelle étape `BuildCliffScree` : rochers éboulés au pied (`FalaiseFootAt`). |

## Déploiement

Master (migration 0154), shard (entraide des animaux) et client en lock-step ; monde régénéré.
Si le `config.json` installé garde `agx_power` 1,1 et `agx_saturation` 1,2, le nouveau look ne
s'applique qu'en reprenant ces deux valeurs (1,2 et 1,3).

## Vérification

- Générateur compilé localement ; `WorldGenTests` complet (nouveaux contrôles PAN-02, LUM-03,
  ORA-48, ORA-49, ORA-50, ORA-51, ORA-52).
- Décors : `build_decor.py` (Blender) pour les cinq objets, `validate_decor.py`, catalogue régénéré.
- Shaders `vortex.frag`, `water.frag`, `sky.frag` compilés avec glslangValidator.
- Syntaxe vérifiée : client (MinGW), shard (g++).
