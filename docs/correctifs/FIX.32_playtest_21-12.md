# FIX.32 — Playtest du 21/12/2026 et test des ceintures

Origine : session de jeu du 21/12/2026, 17:41–18:07 (build PR #1253), carnet `claude/playtest.md`
du Project, constats de Hubert et les miens ; feu vert de Hubert à 18:09 pour tout corriger.
Demande de Hubert (17:58) : un test de changement de ceinture 4 → 6 → 8 emplacements, automatique
et en jeu.

| Constat | Correction |
|---|---|
| BLT-01 — test des ceintures 4 → 6 → 8 (Hubert) | `src/shared/items/BeltCapacity.h` : capacité d'une ceinture (`beltSlots` borné à 4-12) et disposition visible (contenu conservé, cases ajoutées vides, cases au-delà masquées mais gardées). Le shard s'en sert (`BeltCapacity`, `SendBeltLayout`), sans changement de comportement. Test `Test_RealCatalog_BeltUpgrade_4_6_8` sur le vrai catalogue (5135 usée = 4, 5131 cuir robuste = 6, 5132 campagne = 8). Étape de jeu dans le carnet de playtest. |
| FX-03 — rectangle blanc sur le personnage en buvant (Hubert) | `vortex.frag` mode 4 réécrit : densité gaussienne en largeur (plus de plateau au bord du quad), vert pur à faible intensité (plus de HDR 1,6 blanchi par AgX), fondu doux contre la scène, opacité ≤ 0,25. Plans un peu plus étroits (`EngineCells.cpp`). |
| RND-04 — trait horizontal orange au ciel de jour (Hubert) | Cause : l'extinction de l'horizon d'`AnalyticSky` (Rayleigh + Mie) rougit la bande basse même à midi. Bande désaturée vers un blanc bleuté quand le soleil est haut (`sky.frag` et `sky_capture.comp`, donc reflets de l'eau et IBL compris). Le coucher garde son orangé. |
| MER-07 — lisière sous l'horizon | Le lointain sous l'horizon reprend la couleur du ciel analytique au ras de l'horizon (au lieu de `horizonColor`), assombrie vers le bas. |
| MER-08 — mer pâle près des côtes | `water.frag` : absorption plus forte du rouge et du vert en mer, eau peu profonde de mer plus sombre ; lacs inchangés. |
| ORA-53 — colon qui traverse murs et colonnes de la salle de l'Oracle (Hubert) | Les PNJ allaient en ligne droite d'un point d'agenda à l'autre, cordes qui coupaient le rocher. Chaque PNJ d'ambiance du camp ne garde que les points d'agenda à moins de 40° de son point d'attache (corde ≥ 0,94 R ≈ 200 m du centre). Nouveau contrôle : aucun trajet d'agenda à moins de 150 m du centre. |
| ORA-56 — disposition des tentes trop en cercle (Hubert) | Rangées ondulantes (deux sinusoïdes, ±6,5 m), 4 % de trous, un quart des tentes de pèlerins posées en travers, ±1,2 m et ±15° de jeu par tente. |
| ORA-54 — trous d'une tente entière dans les rangs | Une place refusée ne saute plus une tente : on avance d'un mètre et on réessaie. |
| ORA-55 — tentes qui disparaissent au-delà de ~190 m | Imposteurs (`<mesh>_BB.gltf`, Blender) pour les dix tentes du camp : visibles jusqu'à 450 m. |
| RND-05 — image encore un peu éblouissante | Clé d'exposition 0,15 (au lieu de 0,18), `config.json` et défaut du code. |
| FLY-01 — bras en T en vol (/fly) | En vol, l'avatar garde sa pose d'attente au lieu de l'état Chute. |

Non traité : MAP-09 (plaine verte uniforme vers la Pêcherie d'Altenberg). Sonde : la densité
de végétation y est la même qu'ailleurs sur le plateau (≈ 50-90 objets dans 200 m) ; c'est la
densité générale du couvert, à arbitrer (coût de rendu) plutôt qu'un défaut local.

## Déploiement

Master (migration 0155), shard (refactor des ceintures, sans changement de comportement) et
client en lock-step ; monde régénéré (camp de l'Oracle, agendas des PNJ du camp). Si le
`config.json` installé garde `"key": 0.18`, l'exposition ne baisse qu'en reprenant 0,15.

## Vérification

- Générateur compilé localement ; `WorldGenTests` complet (nouveau contrôle ORA-53).
- `ItemCatalogTests` (test des ceintures) compilé et passé localement.
- Décors : `build_decor.py --only` (imposteurs des dix tentes), `validate_decor.py` : 0 écart.
- Shaders `vortex.frag`, `water.frag`, `sky.frag`, `sky_capture.comp` compilés avec glslangValidator.
- Syntaxe vérifiée : client (MinGW), shard (g++).
