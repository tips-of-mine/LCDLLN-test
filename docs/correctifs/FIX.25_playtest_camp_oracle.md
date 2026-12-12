# FIX.25 — Playtest du camp de l'Oracle (ORA-01 à ORA-06)

Origine : carnet de playtest du 12/12/2026 (Claude aux commandes du client, sur le poste du
propriétaire), visite de nuit puis au lever du jour du camp de l'Oracle. Arbitrages du
propriétaire du même jour : Q1 b, Q3 a, Q4 b (avec étoffes au vent), Q5 a, Q6, Q7.

| Constat | Cause | Correction |
|---|---|---|
| ORA-01 — panneaux sans poteau, flottant au-dessus des tentes | Bannières **murales** `Banner_1/2` (potence et étoffe, prévues contre une façade) posées en plein air à 3,4–4,2 m (auberge, échoppes des faux devins, fanions des tentes) ou au sol (champ des épreuves, étoffe sous terre) | Nouvelles bannières **sur mât** plantées au sol : `Banner_Standing_1/2` (unies) ; plus aucune bannière murale dans le camp |
| ORA-02 — panneaux sans symbole | Tissus unis voulus, mais aucun panneau de service au camp (`Oracle.cpp` remplace le village générique, qui pose les `Sign_Service_*`) | `Banner_Service_<service>` : pictogramme du service peint sur l'étoffe (choix du propriétaire), une par service (auberge, potions, armes, armures, temple) et une par enclos d'écurie (5) ; nom localisé au survol, comme les enseignes |
| ORA-01/02 — étoffes « trop fixes » | Aucun mouvement des décors | Les étoffes flottent au vent (voir §1) |
| ORA-03 — texture des menhirs étirée | Menhirs géants (40 m) : texture répétée 8 fois en hauteur mais une seule fois sur le tour (≈ ×6 d'étirement), 8 pans plats | Motif à la même échelle sur le tour et en hauteur (6 répétitions), 18 / 11 / 6 pans, normales lissées |
| ORA-04 — falaise et édifice en aplats gris, base confondue avec le sol la nuit | Rocher = terrain en mode cristal : grandes cellules de ≈ 22 m sans détail ; bleus très sombres la nuit | Seconde échelle de facettes (≈ 4,5 m) dans la couleur et la normale, bleu un peu plus clair, très faible lueur propre (invisible de jour) |
| ORA-05 — nuages irréguliers | À observer | Pas de modification : capture à l'aube à refaire |
| ORA-06 — pas de rotation caméra au clavier | Rotation au seul clic droit + souris | Rotation au clavier, touches **Suppr** (gauche) et **Page suivante** (droite) par défaut, remappables dans Options → Contrôles ; les flèches restent au déplacement (choix du propriétaire) |

## 1. Étoffes au vent

- **Poids** : chaque sommet d'étoffe porte `COLOR_0`, alpha = 1 − poids (0 = attaché à la
  tringle, 1 = bord libre). Un mesh sans `COLOR_0` (alpha 1) ne bouge jamais : les étoffes
  existantes restent fixes tant qu'elles ne sont pas réexportées avec des poids.
- **Matériaux** : seuls les lots des matériaux `MI_Decor_Cloth_*` reçoivent le vent
  (`InstanceBatch::windSway`, `Engine::m_windSwayMaterials`).
- **Shader** : `gbuffer_geometry.vert` — battement le long de l'axe Z local (convention : une
  étoffe est dans le plan X-Y glTF), ondes qui descendent le tissu, poussée dans le sens du
  vent bornée à 16 cm (pas de traversée du poteau), vecteurs de mouvement justes (TAA).
- **Vent** : direction du vent dominant (celle de la houle), horloge de l'eau, force
  `render.wind.cloth_strength` (défaut 1, 0 = étoffes immobiles), ×1,4 sous la pluie, ×2,2
  dans la tempête (`ClothWind.h`, encodage dans les push constants libres de la GeometryPass).
- Limite connue : l'ombre portée de l'étoffe ne bouge pas (passe d'ombre inchangée).

## 2. Rotation de la caméra au clavier

| Clé de config | Défaut | Rôle |
|---|---|---|
| `controls.keybind.camera_left` | `Suppr` | tourne la vue vers la gauche |
| `controls.keybind.camera_right` | `PgSuiv` | tourne la vue vers la droite |
| `controls.camera.key_turn_speed_deg` | `120` | vitesse (°/s), bornée de 30 à 360 |

Noms de touches ajoutés au remappage : `Suppr`, `PgPrec`, `PgSuiv`. Le clic droit + souris
est inchangé ; le tangage (pitch) reste à la souris.

## Fichiers

- Client : `src/client/render/Camera.{h,cpp}`, `src/client/app/EngineUpdateGameplay.cpp`,
  `src/client/app/EngineHelpers.cpp`, `src/client/render/auth/screens/AuthImGuiOptions.cpp`,
  `src/client/render/AuthImGuiRenderer.h`, `src/client/render/ClothWind.h`,
  `src/client/render/InstanceBatch.h`, `src/client/render/GeometryPass.{h,cpp}`,
  `src/client/app/EngineWorld.cpp`, `src/client/app/Engine.h`, `src/client/world/ServiceSigns.h`,
  `config.json`
- Shaders : `game/data/shaders/gbuffer_geometry.vert` (+ `.spv`), `game/data/shaders/terrain.frag`
- Générateur : `tools/world_gen/lib/Oracle.cpp`, `tools/world_gen/lib/OracleTrials.cpp`
- Assets : `tools/asset_pipeline/decor/{build_decor.py,decor_props.py,decor_specs.json,decor_textures.py}`,
  `Banner_Standing_1/2`, `Banner_Service_{auberge,ecurie,potions,armes,armures,temple}`,
  `T_Decor_Cloth_Pictos_*`, `Oracle_Menhir_Giant_1/2` (LOD et billboards), `catalog.json`
- Lore : v1.0.156 → v1.0.157, `docs/world/LORE_BD.md` §16.83

## Tests

| Test | Ajout |
|---|---|
| `orbital_camera_keyboard_tests` (nouveau) | sens, proportionnalité, bornes de vitesse et de pas de temps, pitch inchangé |
| `cloth_wind_tests` (nouveau) | encodage temps / direction / force, mot 0 réservé, météo |
| `service_signs_tests` | bannières de service reconnues comme enseignes, bannières unies non |
| `world_gen_tests` (Oracle) | aucune bannière murale dans le camp, bannières plantées au sol, une par service, cinq écuries |
| `validate_decor.py` | 8 nouveaux assets (cotes, budgets, LOD), menhirs refaits |

## Déploiement

Client et monde régénéré par la CI. Pas de serveur à redéployer.
