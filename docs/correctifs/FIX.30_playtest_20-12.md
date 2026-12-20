# FIX.30 — Playtest du 20/12/2026 (personnage claude20122026v1)

Origine : session de jeu du 20/12/2026 (build PR #1251), carnet `claude/playtest.md` du Project,
constats de Hubert (10:44, 10:55, 11:00) et les miens, validés par Hubert. Réponses aux questions
de réalisation (11:07) : halo de soin et « +XX PV » ; torches sur les façades, braseros sur les
places et torches sur les chemins **seulement aux abords** des localités ; entraide à 15 m, fuite
des lapins et cerfs, fuite à 5 niveaux d'écart ; lanterne en haut des poteaux et nom de la
destination sur chaque flèche.

| Constat | Correction |
|---|---|
| LUM-01 — aucune lumière la nuit dans les hameaux, villages et villes | Nouvelle étape du générateur `LightSettlements` (`tools/world_gen/lib/Lighting.cpp`, après les poteaux) : torche murale (`Wall_Torch_Bracket_1`) à côté de la porte de chaque maison (une sur deux dans les grandes villes et capitales ; hameaux et fermes générés compris), quatre braseros sur perche (`Brazier_Pole_1`) au bord de la place, torches sur perche (`Torch_Pole_1`) tous les 24 m le long de chaque route jusqu'à 150 m au-delà du bord. Lumières de cellule allumées la nuit (`auto_night_light`). Orhendal : 19 portes, 4 braseros, 12 torches d'abords. |
| ORH-22 — chaudron de la place sans feu | Feu sous le chaudron des hameaux et villages, et des camps (bûcherons, mine, bandits), allumé jour et nuit. |
| Flammes des torches et braseros | Le client dessine une flamme pour les nouveaux types de lumière `fire_small` (×0,35), `torch_flame` (×0,18) et `lantern` (×0,08) en plus des bûchers `fire` (×1) : portée proportionnelle à la taille (120 m au moins), une seule couche pour les petites flammes, 96 flammes au plus (les plus proches) — une ville en compte plusieurs centaines. |
| PAN-01 — poteaux illisibles et invisibles la nuit | Lanterne (`Lantern_Globe_1`, ×0,6) posée sur chaque poteau indicateur, allumée la nuit. Chaque flèche porte un nom : destination de la route (ville ou lieu du master, jonctions franchies jusqu'à deux fois, villes secrètes exclues), direction et distance, écrites dans `zone.json` (`world.signposts`) ; le client les affiche à moins de 14 m du poteau sur un cartouche sombre (« Lhumbrecht · 8,7 km » avec « » » ou « « » du côté de la destination). |
| MOB-01 — sangliers sans comportement de groupe | Archétypes : `behavior.pack` (groupe d'entraide), `behavior.assistRadius` (15 m par défaut), `behavior.flee` (animal craintif). Frappé, un animal de groupe alerte ses congénères dans le rayon : ils attaquent le joueur, ou fuient avec lui si le joueur a 5 niveaux de plus (`kFleeLevelGap`). Nouvel état d'IA `Flee` (≈ 6 s, sans riposte, au plus 1,6 × la laisse), puis retour au poste. Sangliers et sanglier alpha : groupe « sanglier » ; loups et loup corrompu : « loup » ; lapin et cerf : fuite. |
| ORH-23 — poulailler sans poules | Poule (archétype 277, ni attaquable ni hostile, craintive) : décor procédural `Animal_Chicken` (`decor_props.py`, Blender) et objet mobile `poule` ; 3 à 5 poules devant chaque poulailler (`poules_<cellule>_N`, laisse 7 m, réapparition 120 s). Seule exception à la règle ANI-02 (animaux domestiques). |
| FX-01 — aucun effet quand on boit une potion | Le shard envoie tout de suite les PV rendus (synchronisation des PV avec le nouveau drapeau `kCombatEventFlagHeal`, `damage` = PV rendus) ; le client fait monter un halo vert (flamme additive teintée) autour du personnage pendant 1,2 s et affiche « +XX PV » en vert au-dessus de lui. Le HUD n'attend plus la régénération. |
| MMP-01 — la mini-carte ne suit pas la rotation | La mini-carte tourne avec le regard : la flèche du joueur reste au centre, pointée vers le haut ; entités, marqueurs de quête, arc et pastille de guidage tournent ; repère « N » sur le bord. |
| CTL-06 — E fait asseoir au lieu de parler | Un PNJ (fixe ou d'ambiance parlant), un coffre ou un levier à portée passe avant un siège. |
| HUD-18 — « Marchand / Marchand » | Pas de seconde ligne quand le titre répète le nom (`SameDisplayTitle`). |
| MAP-06 — carte coupée en bas | Taille de la fenêtre bornée à 95 % de la vue dans les deux sens. |
| CHT-05 / CHT-06 — commandes tronquées (« pos », « falaised », « z/places ») | Les caractères tapés avant l'activation du champ sont gardés puis insérés ; plus de sélection de toute la ligne à l'activation (le caractère suivant la remplaçait) ; ligne vidée à chaque ouverture. |
| MER-01 — mer « piscine » | `water.frag` : turquoise moins vif, bleu du large plus sombre, teinte selon la profondeur verticale du fond, taches de fond (herbiers, sable) qui rompent l'aplat. |
| MER-02 — vagues en rayures | Fronts de houle tordus aussi sur la grille près du joueur (variété ≥ 0,7), clapot plus marqué. |
| MER-03 — pas d'horizon | Reflet du ciel atténué au loin (jusqu'à −28 % à 900 m) : le large reste plus sombre que le ciel. |
| MER-04 — aucun reflet du ciel ni du soleil | Mer : reflet du ciel par la normale complète, sans flou (mip 0), plafond 0,75 ; éclats du soleil (part HDR du ciel) sur la houle. |
| FAL-01 — falaises de craie blanches à facettes | `terrain.frag` : la couche « neige » des pentes raides sous 1 800 m est rendue en craie (grain, relief et rugosité de la roche, crème atténué, strates, lits de silex). |
| AVA-03 — nage bras écartés | Flottaison plus basse (zone de surface 0,75 m au lieu de 0,25 m) : épaules au ras de l'eau, bras de la nage dans l'eau. |
| MAP-07 — ports et plage loin de la mer | Un port, un ponton ou une plage non posé à la main est amené sur la côte franche la plus proche de sa case (6 km au plus) : terre au sec (5 à 15 m au-dessus de la mer, règle des lieux du master) avec la mer à moins de 200 m dans trois directions sur seize. Plage d'échouage des barques, Port de Brenhaval (≈ 120 m vers la mer), Ponton de Thrival, Port d'Ostrevan et Port des contrebandiers déplacés ; Port Franc, Port de pêche abandonné et Hayfen gardés (pas de côte franche trouvée). |

## Non traité dans cette PR

- Éclairage porté par le personnage la nuit (torche, potion de vision nocturne) : idée de Hubert,
  à concevoir plus tard (hors des localités, les chemins ne sont pas éclairés).
- Cerf des clairières sans modèle d'animal (affiché en humanoïde) ; ours non plus.

## Vérification

- Générateur compilé et sondé localement (Orhendal) ; `WorldGenTests` complet en local (631 contrôles,
  dont les nouveaux LUM-01, PAN-01, ORH-23). Décors : `validate_decor.py`, `build_entity_props.py --check`, catalogue régénéré.
- Shaders `water.frag` et `terrain.frag` compilés avec glslangValidator.
- Syntaxe vérifiée : client (MinGW), shard (g++) ; test `CreatureArchetypeLibraryTests::TestPackAndFlee`.
