# Rendu naturel (12/12/2026)

Demande du propriétaire : que le moteur produise des éléments naturels proches de ses
photographies de référence (grès de Wadi Rum et d'Arches, Monument Valley, rivière de
montagne en forêt de conifères, cascade turquoise, rais de lumière en sous-bois, grottes
marines). Cinq faiblesses du rendu ont été corrigées dans une seule livraison.

Toutes les améliorations se règlent ou se coupent sans recompiler (`config.json`, bloc
`render`). Les valeurs ci-dessous sont les défauts du moteur.

## 1. Tonemapping AgX

| Avant | Après |
|---|---|
| ACES approché (Narkowicz) + gamma 2,2 fixe | AgX (Blender 4) + encodage sRGB exact |
| hautes lumières saturées qui virent au jaune ou à l'orange (feux, magie, couchers) | hautes lumières qui se désaturent vers le blanc en gardant leur teinte |

- Shader : `game/data/shaders/tonemap.frag`. Copie CPU de référence et calibrage :
  `src/client/render/ToneCurves.h`. Toute modification d'une courbe doit être reportée
  dans les deux fichiers.
- La luminosité moyenne est conservée : `tone::AgxExposureMatch` recale l'exposition
  pour que le gris moyen (0,18) s'affiche comme avec l'ancienne chaîne. L'exposition
  automatique et les réglages de zone restent donc valables.
- Réglages `render.tonemap` : `curve` (`agx` ou `aces` pour revenir au rendu d'avant),
  `agx_power` (1,1, contraste du look), `agx_saturation` (1,2).

## 2. Ombres douces (PCSS) et ombres de contact

- `lighting.frag`, `ShadowVisibility` : sur les cascades 0 à 2, recherche des occulteurs
  puis filtrage de Poisson de 16 points tourné par pixel (bruit lissé par le TAA). La
  pénombre est proportionnelle à la distance entre la surface et l'occulteur : nette au
  pied d'un arbre, floue au bout de son ombre. Les échelles en mètres sont lues dans la
  matrice orthographique de chaque cascade. La cascade 3 garde le PCF 3×3.
- `ContactShadow` : marche de 12 pas vers le soleil dans le tampon de profondeur
  (jusqu'à 50 m de la caméra). Elle ancre au sol les personnages, pieds de meubles,
  cailloux et détails trop fins pour les cascades. Désactivée sur le feuillage.
- Données : champs ajoutés en fin de l'UBO des ombres (`LightingPass::ShadowUbo`, 368 o) :
  vue-projection caméra, `softParams`, `surfaceParams`.
- Réglages `render.shadows` : `pcss` (false = PCF d'avant), `sun_size` (0,02),
  `contact_length_m` (0,6 ; 0 = désactivées).

## 3. Reflets en espace écran (SSR) et sols mouillés

- Passe `ScreenSpaceReflectionPass` (`ssr.vert` / `ssr.frag`), dessinée dans la passe
  « Water » juste après la copie de la scène éclairée et **avant** l'eau (qui garde son
  propre reflet, EAU.3/EAU.4).
- Mélange additif signé : le shader écrit la correction « reflet réel − reflet de ciel
  déjà ajouté par l'éclairage ». Sans rayon touché et par temps sec, l'image est
  inchangée.
- Surfaces concernées : rugosité sous `roughness_cutoff` (métal, dalles polies,
  cristaux). Par pluie ou orage, les surfaces tournées vers le ciel deviennent humides
  (diffus assombri) et des flaques (motif monde de quelques mètres) deviennent des
  miroirs. Pas de pluie sur la Lune.
- Réglages `render.ssr` : `enabled`, `intensity` (1), `max_distance_m` (60),
  `roughness_cutoff` (0,45), `rain_wetness` (0,8).

## 4. Ambiance par biome

- Module `src/client/render/VisualMood.{h,cpp}` (testé), piloté par
  `Engine::UpdateVisualMood` (`src/client/app/EngineVisual.cpp`).
- L'ambiance sous le joueur est déterminée par la carte résidente (Enfers, Lune,
  Intérieurs), sinon par le biome du lore de la cellule (même grille que les ambiances
  sonores). Elle est recalculée toutes les 0,5 s, puis fondue en quelques secondes.
- Chaque ambiance porte une balance des blancs, une saturation, un contraste, un virage
  des ombres, un vignettage et la densité de la brume lointaine (perspective aérienne).

| Ambiance | Caractère |
|---|---|
| plaine | quasi neutre, à peine plus vivante |
| forêt | ombres vert-bleu, air chargé (rais de lumière) |
| désert | grès chaud et contrasté, ombres bleutées par le ciel, air sec |
| montagne | air pur, lumière franche |
| neige | froide, légèrement désaturée |
| marais | délavé, vert-jaune, brumeux |
| côte | eaux turquoise, lumière claire |
| Enfers | braises rouge-orangé, contraste fort, bords sombres |
| Lune | froide et sans couleur |
| intérieurs | torches chaudes, bords resserrés |

- La pluie délave, refroidit et épaissit l'air (`ApplyRain`).
- Réglages `render.mood` : `enabled`, `strength` (0 neutre, 1 normal, 2 accentué),
  `transition_s` (4), `force` (nom d'ambiance pour essai, vide = automatique).

## 5. Feuillage translucide et peau

- La classe de surface est écrite dans les 2 bits d'alpha de GBufferB, qui étaient
  inutilisés : 1/3 = peau (avatars animés, `SkinnedRenderer` : `surfaceClass = 1`),
  2/3 = feuillage (matériaux à découpe alpha et impostors de végétation), 1 = standard.
- Feuillage : la lumière du soleil traverse feuilles et herbes à contre-jour (lueur
  vert-jaune des sous-bois ensoleillés).
- Peau : éclairage enveloppant teinté de rouge à la limite ombre/lumière (diffusion sous
  la surface approchée). Ignoré sur les parties métalliques.
- Réglages `render.translucency` : `foliage` (0,8), `skin` (0,6) ; 0 = désactivé.

## Revenir au rendu d'avant

```json
"render": {
    "tonemap": { "curve": "aces" },
    "mood":    { "enabled": false },
    "shadows": { "pcss": false, "contact_length_m": 0.0 },
    "ssr":     { "enabled": false },
    "translucency": { "foliage": 0.0, "skin": 0.0 }
}
```

## Coût

Ordre de grandeur sur un GPU de bureau en 1080p : les ombres PCSS lisent 24 échantillons
au lieu de 9 ; les ombres de contact 12 pas (pixels à moins de 50 m) ; le SSR 36 pas plus
5 d'affinage (surfaces lisses ou mouillées seulement) ; tonemapping et ambiance coûtent
quelques instructions par pixel. Si la cadence baisse, couper d'abord `render.ssr` puis
`render.shadows.pcss`.

## Tests

`natural_rendering_tests` (`src/client/render/tests/NaturalRenderingTests.cpp`) vérifie :
- courbe AgX croissante, bornée, sans NaN ;
- gris moyen aligné sur l'ancienne chaîne ;
- teinte d'un feu conservée ;
- encodage sRGB continu ;
- bornes et caractère de chaque ambiance ;
- force et fondu des ambiances, effet de la pluie.

Les shaders sont compilés par la CI (`tools/compile_game_shaders.ps1`).
