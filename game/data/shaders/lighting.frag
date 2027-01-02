#version 450

// Deferred lighting pass – PBR metallic/roughness (UE4-like).
//
// Reads:
//   GBufferA (binding 0) – albedo, R8G8B8A8_SRGB  (hardware linearises on sample)
//   GBufferB (binding 1) – world normal, A2B10G10R10_UNORM, encoded as N*0.5+0.5
//   GBufferC (binding 2) – ORM, R8G8B8A8_UNORM: R=AO, G=Roughness, B=Metallic
//   Depth    (binding 3) – scene depth, D32_SFLOAT, sampled as float in .r
//   (M05.4)  binding 4 – irradiance cubemap, 5 – prefiltered specular cubemap, 6 – BRDF LUT
//   (M06.4)  binding 7 – SSAO_Blur (R16F, .r = screen-space AO)
//   (M17.3)  binding 8 – DecalOverlay (RGBA, rgb = decal albedo, a = blend)
//   (M45.7)  binding 9 – DDGI irradiance atlas (RGBA16F). Lu UNIQUEMENT si
//                        useDdgi > 0.5 ; sinon binding lié à un fallback valide
//                        mais jamais échantillonné (rendu byte-identique).
//
// Outputs:
//   outSceneColorHDR (location 0) – SceneColor_HDR, R16G16B16A16_SFLOAT
//
// Push constants (224 bytes, fragment stage ; +80 o DDGI/pad ajoutés en M45.7):
//   mat4  invVP         – inverse view-projection matrix
//   vec4  cameraPos     – camera world-space position (xyz, w unused)
//   vec4  lightDir      – normalised direction *toward* the light (xyz, w unused)
//   vec4  lightColor    – RGB radiance (color * intensity, w unused)
//   vec4  ambientColor  – constant ambient RGB (fallback when useIBL == 0)
//   vec4  skyColor      – RGB couleur du ciel pour les pixels sans géométrie
//                         (depth == 1.0). Pilotée par DayNightCycle
//                         (skyHorizon) côté CPU. w = 1.0 si SkyPass est
//                         ready (alors on lit GBufferA pour la sky), 0.0
//                         si on utilise la flat skyColor.
//   float useIBL        – 0.0 = constant ambient ; [1, 2] = IBL, atténué de (useIBL - 1) (zones sombres)
//   float useDdgi       – M45.7 : 1.0 = ajoute l'irradiance DDGI dynamique, 0.0 = inchangé
//   vec3  pad0..2       – padding (alignement vec4)
//   vec4  ddgiOrigin    – xyz origine monde grille (m)
//   vec4  ddgiSpacing   – xyz espacement par axe (m)
//   vec4  ddgiCounts    – xyz nb sondes par axe ; w = irradianceTexels
//   vec4  ddgiAtlas     – x atlasCols, y atlasRows, z tileSize, w intensity
//
// M45.1 — Perspective aérienne (upgrade du brouillard de distance) :
//   lightColor.w = aerialDensity   – densité d'extinction (1/m). <= 0 désactive.
//   ambientColor.w = aerialInscatter – force du halo directionnel vers le soleil.
//   fogStart (cameraPos.w) = rayon clair ; fogEnd (lightDir.w) = distance de
//   fondu complet (garantit le masquage de la coupe de distance des props).

layout(location = 0) in  vec2 inUV;
layout(location = 0) out vec4 outSceneColorHDR;

// ---- GBuffer samplers -------------------------------------------------------
layout(set = 0, binding = 0) uniform sampler2D gbufA;       // albedo (sRGB->linear)
layout(set = 0, binding = 1) uniform sampler2D gbufB;       // normal  [0,1] encoded
layout(set = 0, binding = 2) uniform sampler2D gbufC;       // ORM     [0,1]
layout(set = 0, binding = 3) uniform sampler2D depthTex;    // depth, .r = [0,1]
layout(set = 0, binding = 4) uniform samplerCube irradianceMap;  // M05.4 diffuse IBL
layout(set = 0, binding = 5) uniform samplerCube prefilterMap;  // M05.4 specular IBL
layout(set = 0, binding = 6) uniform sampler2D   brdfLut;       // M05.4 BRDF LUT (scale, bias)
layout(set = 0, binding = 7) uniform sampler2D   ssaoTex;       // M06.4 SSAO_Blur (R16F, .r = AO)
layout(set = 0, binding = 8) uniform sampler2D   decalOverlayTex;
layout(set = 0, binding = 9) uniform sampler2D   ddgiIrradiance; // M45.7 atlas irradiance DDGI (RGBA16F)

// ---- CSM — Ombres cascades --------------------------------------------------
// binding 10 : 4 shadow maps (depth Vulkan [0,1], sampler nearest clamp, compare
//   manuel comme volumetric_fog.frag — PAS de sampler2DShadow).
// binding 11 : UBO cascades (std140). shadowParams : x=useShadows, y=texelSize
//   (1/résolution), z=biasConstant, w=biasSlopeMax.
layout(set = 0, binding = 10) uniform sampler2D uShadowMaps[4];
//
// Rendu naturel (12/12/2026) — champs ajoutés en fin d'UBO (LightingPass::ShadowUbo) :
//   viewProj      : vue-projection caméra (ombres de contact en espace écran).
//   softParams    : x = ombres douces PCSS (0/1), y = taille apparente du soleil
//                   (pénombre en m par m de distance à l'occulteur), z = longueur des
//                   ombres de contact (m, 0 = désactivées), w = indice de frame (bruit).
//   surfaceParams : x = translucidité du feuillage, y = diffusion de la peau, zw réservés.
layout(set = 0, binding = 11) uniform ShadowUbo
{
    mat4 lightViewProj[4];
    vec4 shadowParams;
    mat4 viewProj;
    vec4 softParams;
    vec4 surfaceParams;
    vec4 ambianceZone;   // ORA-47 : x, z, rayon (m), assombrissement (0 = aucune zone)
    vec4 ambianceZoneY;  // x = plancher (m), y = plafond (m)
    vec4 roomProbe[6];   // METEO.1 : sonde de la salle close (+X, -X, +Y, -Y, +Z, -Z), InteriorProbe.h
} uShadow;

// METEO.1 — lumière ambiante de la salle close dans la direction \p d (unitaire).
vec3 RoomProbe(vec3 d)
{
    vec3 w = d * d;
    return w.x * uShadow.roomProbe[d.x >= 0.0 ? 0 : 1].rgb
         + w.y * uShadow.roomProbe[d.y >= 0.0 ? 2 : 3].rgb
         + w.z * uShadow.roomProbe[d.z >= 0.0 ? 4 : 5].rgb;
}

// Playtest ORA-47 (22/12/2026) — assombrissement de la zone d'ambiance AU POINT ÉCLAIRÉ, même
// formule que Engine::AmbianceDarknessAt (bord adouci sur le dernier quart du rayon et sur
// 4 m au-dessus du plafond / sous le plancher). Le soleil et le ciel sont éteints dans la
// salle, quelle que soit la position du joueur.
float AmbianceZoneDarkness(vec3 P)
{
    float dk = uShadow.ambianceZone.w;
    if (dk <= 0.0) return 0.0;
    float r = uShadow.ambianceZone.z;
    float d = length(P.xz - uShadow.ambianceZone.xy);
    float edge = max(1.0, 0.25 * r);
    float radial = clamp((r - d) / edge, 0.0, 1.0);
    float up = clamp((uShadow.ambianceZoneY.y + 4.0 - P.y) / 4.0, 0.0, 1.0);
    float down = clamp((P.y - (uShadow.ambianceZoneY.x - 4.0)) / 4.0, 0.0, 1.0);
    return dk * radial * min(up, down);
}

// ---- Lumières ponctuelles (point lights) ------------------------------------
// binding 12 : UBO std140. count.x = nb actives [0..64] ; lights[i].posRadius
// (xyz=position monde m, w=rayon m) ; lights[i].colorIntensity (rgb=couleur
// linéaire, a=intensité×intensity_scale). Pas d'ombre (v1).
struct PointLightStd140
{
    vec4 posRadius;
    vec4 colorIntensity;
};
layout(set = 0, binding = 12) uniform PointLightUbo
{
    uvec4 count;
    PointLightStd140 lights[64];
} uPoint;

// ---- Météo au sol (METEO.2) ---------------------------------------------------
// Neige, flaques, ciel couvert et empreintes. Miroir CPU : SnowTracks.h (en-tête, empreintes)
// et LightingPass.cpp (décalages). Grille de 64 × 64 cases d'un mètre (WeatherShelter.h).
struct SnowPrint
{
    vec4 positionStrength; // xyz, netteté
    vec4 axisSize;         // direction du pied (x, z), demi-longueur, demi-largeur
};
layout(std430, set = 0, binding = 13) readonly buffer WeatherGround
{
    vec4 snow;    // manteau partout, manteau en altitude, limite de neige (m), demi-bande (m)
    vec4 ground;  // sol mouillé, 1 = à calculer, décalage XZ du motif (m)
    vec4 sky;     // rgb du ciel couvert, part
    vec4 grid;    // coin XZ, côté d'une case, cases par côté
    vec4 extra;   // x = 1 s'il y a des empreintes
    vec4 mist;      // brume au sol, altitude de référence (m), nappes, irrégularité du brouillard
    vec4 mistDrift; // xy = dérive des nappes (m)
    vec4 mistColor; // rgb
    float heights[4096];
    uint cells[8192];     // quatre numéros de 16 bits par case
    SnowPrint prints[512];
} uWeather;

float WeatherHash(vec2 p)
{
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}
float WeatherNoise(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(WeatherHash(i), WeatherHash(i + vec2(1.0, 0.0)), f.x),
               mix(WeatherHash(i + vec2(0.0, 1.0)), WeatherHash(i + vec2(1.0, 1.0)), f.x), f.y);
}

// METEO.3 — part [0, 1] de brume au sol et de nappes entre la caméra et un point à `dist` mètres.
// Marche courte, pas resserrés près de l'œil. Brume du matin : basse (1,3 m), presque continue ;
// nappes : plus hautes, séparées par de l'air clair, elles dérivent avec le vent. Rien à moins de
// quelques mètres de la caméra : le personnage suivi n'est pas voilé.
float GroundMist(vec3 eye, vec3 dir, float dist)
{
    float reach = min(dist, 170.0);
    if (reach <= 5.0) return 0.0;
    const int kSteps = 9;
    float tau = 0.0, prev = 5.0;
    vec2 origin = uWeather.ground.zw + uWeather.mistDrift.xy;
    for (int i = 1; i <= kSteps; ++i)
    {
        float u = float(i) / float(kSteps);
        float t = 5.0 + (reach - 5.0) * u * u;
        float mid = 0.5 * (prev + t);
        vec3 p = eye + dir * mid;
        float h = max(p.y - uWeather.mist.y, 0.0);
        vec2 q = p.xz + origin;
        float wide = WeatherNoise(q * 0.035);
        float fine = WeatherNoise(q * 0.13 + 31.0);
        float d = uWeather.mist.x * 0.052 * exp(-h / 1.3) * (0.45 + 1.1 * mix(wide, fine, 0.4));
        d += uWeather.mist.z * 0.085 * exp(-h / 4.5) * smoothstep(0.50, 0.74, wide * 0.72 + fine * 0.28);
        tau += d * (t - prev) * smoothstep(5.0, 16.0, mid);
        prev = t;
    }
    return 1.0 - exp(-tau);
}

// Part du ciel que voit P [0, 1] : 0 sous un toit, 1 dehors. Comparaison case par case, adoucie
// sur un mètre. Marge de 1,1 à 1,9 m : la surface d'un toit est à peine sous la hauteur notée
// (tiers bas de la pièce), le sol d'une maison l'est d'au moins 2 m. Hors de la grille : dehors.
float SkyExposure(vec3 P)
{
    int n = int(uWeather.grid.w);
    if (n <= 0) return 1.0;
    vec2 g = (P.xz - uWeather.grid.xy) / uWeather.grid.z - 0.5;
    ivec2 c = ivec2(floor(g));
    vec2 f = g - vec2(c);
    float e[4];
    for (int k = 0; k < 4; ++k)
    {
        ivec2 q = c + ivec2(k & 1, k >> 1);
        e[k] = 1.0;
        if (q.x >= 0 && q.y >= 0 && q.x < n && q.y < n)
            e[k] = smoothstep(-1.9, -1.1, P.y - uWeather.heights[q.y * n + q.x]);
    }
    return mix(mix(e[0], e[1], f.x), mix(e[2], e[3], f.x), f.y);
}

// Empreintes : x = creux du pied, y = bourrelet de neige autour.
vec2 SnowPrintAt(vec3 P)
{
    if (uWeather.extra.x < 0.5) return vec2(0.0);
    int n = int(uWeather.grid.w);
    ivec2 c = ivec2(floor((P.xz - uWeather.grid.xy) / uWeather.grid.z));
    if (c.x < 0 || c.y < 0 || c.x >= n || c.y >= n) return vec2(0.0);
    int at = (c.y * n + c.x) * 2;
    vec2 r = vec2(0.0);
    for (int k = 0; k < 4; ++k)
    {
        uint number = (uWeather.cells[at + (k >> 1)] >> uint((k & 1) * 16)) & 0xFFFFu;
        if (number == 0u) break;
        SnowPrint p = uWeather.prints[number - 1u];
        vec3 d = P - p.positionStrength.xyz;
        if (abs(d.y) > 0.45) continue;
        vec2 dir = p.axisSize.xy;
        float u = dot(d.xz, dir) / p.axisSize.z;
        float v = (d.x * dir.y - d.z * dir.x) / (p.axisSize.w * (0.88 + 0.16 * u));
        float q = length(vec2(u, v));
        r.x = max(r.x, (1.0 - smoothstep(0.78, 1.0, q)) * p.positionStrength.w);
        r.y = max(r.y, smoothstep(0.92, 1.05, q) * (1.0 - smoothstep(1.08, 1.35, q)) * p.positionStrength.w);
    }
    return r;
}

// ---- Push constants ---------------------------------------------------------
layout(push_constant) uniform PC
{
    mat4  invVP;        // inverse view-projection (for world position reconstruction)
    vec4  cameraPos;    // xyz = camera world-space position ; w = aerial fogStart (m)
    vec4  lightDir;     // xyz = normalised direction toward the sun ; w = aerial fogEnd (m)
    vec4  lightColor;   // xyz = RGB radiance (color * intensity) ; w = aerialDensity (1/m)
    vec4  ambientColor; // xyz = constant ambient RGB (fallback) ; w = aerialInscatter
    vec4  skyColor;     // rgb = couleur du ciel flat (fallback) ; w = 1.0 si SkyPass ready
    float useIBL;       // 1.0 = use IBL, 0.0 = constant ambient
    // --- M45.7 — DDGI dynamique (ADDITIF). useDdgi=0 (défaut) => aucun changement.
    // useIBL+useDdgi+pad0+pad1 = 16 o pour aligner les vec4 DDGI sur 16 (std140). ---
    float useDdgi;      // 1.0 = ajoute l'irradiance DDGI dynamique, 0.0 = inchangé
    float aerialSkyModel; // 1.0 = teinte aerial = ciel ANALYTIQUE évalué par rayon (chantier 2026-07-20) ; 0.0 = skyColor legacy (ex-pad0)
    float aerialSunY;   // Y de la direction RÉELLE du soleil (teinte aerial ; ex-pad1)
    vec4  ddgiOrigin;   // xyz = origine monde grille (mètres) ; w = X de la direction réelle du soleil
    vec4  ddgiSpacing;  // xyz = espacement par axe (mètres) ; w = Z de la direction réelle du soleil
    vec4  ddgiCounts;   // xyz = nb sondes par axe ; w = irradianceTexels (côté hors bordure)
    vec4  ddgiAtlas;    // x = atlasCols, y = atlasRows, z = tileSize (texels+2), w = intensity
} pc;

// M45.7 — Encodage octaédrique direction -> (u,v) ∈ [0,1]². Inverse de
// OctaToDir (tools/impostor_builder/OctahedralMap.h) : MÊME convention que la
// passe d'écriture ddgi_update.comp, sinon l'échantillonnage serait décalé.
vec2 ddgiDirToOcta(vec3 dir)
{
    vec3 n = dir / max(abs(dir.x) + abs(dir.y) + abs(dir.z), 1e-8);
    vec2 uv;
    if (n.z >= 0.0)
    {
        uv = n.xy;
    }
    else
    {
        // Repli de l'hémisphère inférieur (symétrique d'OctaToDir).
        uv = vec2((1.0 - abs(n.y)) * (n.x >= 0.0 ? 1.0 : -1.0),
                  (1.0 - abs(n.x)) * (n.y >= 0.0 ? 1.0 : -1.0));
    }
    return uv * 0.5 + 0.5; // [-1,1] -> [0,1]
}

// M45.7 — Échantillonne l'irradiance DDGI d'UNE sonde, donnée par ses indices
// de grille entiers (gridIdx = ix,iy,iz en float), selon la normale N.
// Déplie en (col,row) selon le packing M45.6 (col = ix + iz*counts.x, row = iy),
// encode N en octaédrique -> texel intérieur dans la tuile, échantillonne l'atlas.
// (Logique factorisée depuis l'ancien ddgiSampleNearest — packing inchangé.)
vec3 ddgiSampleProbe(vec3 gridIdx, vec3 N)
{
    vec3 counts = max(pc.ddgiCounts.xyz, vec3(1.0));
    vec3 gi = clamp(gridIdx, vec3(0.0), counts - 1.0);

    float atlasCols = max(pc.ddgiAtlas.x, 1.0);
    float atlasRows = max(pc.ddgiAtlas.y, 1.0);
    float tileSize  = max(pc.ddgiAtlas.z, 3.0);
    float texels    = max(pc.ddgiCounts.w, 1.0); // côté octaédrique hors bordure

    // Déplie l'indice de grille en (col,row) selon le packing M45.6.
    float col = gi.x + gi.z * counts.x;
    float row = gi.y;

    // Octa (u,v) sur N -> texel intérieur [1, tileSize-2]. On borne dans
    // [1, texels] (la bordure 1px n'est pas mise à jour par ddgi_update.comp en v1).
    vec2 octa  = ddgiDirToOcta(normalize(N));
    vec2 local = clamp(vec2(1.0) + octa * texels, vec2(1.0), vec2(texels)); // décalage bordure 1px

    // Coord pixel (centre du texel) dans l'atlas -> UV [0,1].
    vec2 pixel = vec2(col * tileSize, row * tileSize) + local;
    vec2 uv = (pixel + 0.5) / vec2(atlasCols * tileSize, atlasRows * tileSize);

    return texture(ddgiIrradiance, uv).rgb;
}

// M45.7b — Échantillonne l'irradiance DDGI pour la position monde P selon la
// normale N avec INTERPOLATION TRILINÉAIRE sur les 8 sondes englobantes,
// pondérée par la normale (anti-leak doux, sans Chebyshev).
//
// DDGI APPROCHÉE : il n'y a PAS de terme de visibilité/profondeur par sonde
// (Chebyshev) car cela exigerait du ray-tracing ou un rendu de profondeur par
// sonde, non disponible ici. La pondération normale ci-dessous (favorise les
// sondes « devant » la surface) atténue le light-leak mais ne le supprime pas.
vec3 ddgiSampleTrilinear(vec3 P, vec3 N)
{
    vec3 counts = max(pc.ddgiCounts.xyz, vec3(1.0));
    // Coords continues dans la grille.
    vec3 gf   = (P - pc.ddgiOrigin.xyz) / max(pc.ddgiSpacing.xyz, vec3(1e-4));
    vec3 base = floor(gf);
    vec3 frac = clamp(gf - base, 0.0, 1.0);

    vec3  accumIrr = vec3(0.0);
    float accumW   = 0.0;

    // Parcours des 8 coins o ∈ {0,1}^3 du cube de sondes englobant.
    for (int i = 0; i < 8; ++i)
    {
        vec3 o = vec3(float(i & 1), float((i >> 1) & 1), float((i >> 2) & 1));
        vec3 gi = clamp(base + o, vec3(0.0), counts - 1.0);

        // Poids trilinéaire : produit par axe de frac (si o=1) ou 1-frac (si o=0).
        vec3  tw  = mix(vec3(1.0) - frac, frac, o);
        float wTri = tw.x * tw.y * tw.z;

        // Pondération par la normale : favorise les sondes situées « devant » la
        // surface (anti-leak doux). Poids ∈ [0.05, 1.05].
        vec3  probePos   = pc.ddgiOrigin.xyz + gi * pc.ddgiSpacing.xyz;
        vec3  dirToProbe = normalize(probePos - P);
        float wN = max(dot(dirToProbe, N), 0.0);
        wN = wN * 0.5 + 0.5;
        wN = wN * wN + 0.05;

        float w = wTri * wN;
        accumIrr += ddgiSampleProbe(gi, N) * w;
        accumW   += w;
    }

    // Repli sur la sonde la plus proche si tous les poids sont négligeables.
    return (accumW > 1e-5)
        ? accumIrr / accumW
        : ddgiSampleProbe(clamp(floor(gf + 0.5), vec3(0.0), counts - 1.0), N);
}

// M45.1 — exposant d'anisotropie du halo directionnel d'inscattering vers le
// soleil. Plus élevé = halo plus concentré autour du disque solaire. Constante
// (pas de slot push-constant libre) ; ajuster ici si besoin de réglage visuel.
const float kAerialSunExponent = 8.0;

// Chantier perspective aérienne 2026-07-20 — mini-évaluation du ciel
// ANALYTIQUE (mêmes constantes physiques que sky.frag, marche réduite
// 4 échantillons vue × 2 vers le soleil au lieu de 8×4) pour la TEINTE de la
// perspective aérienne : le terrain lointain converge vers la couleur du ciel
// analytique dans SA direction (chaud côté soleil au couchant, froid à
// l'opposé, bleuté le jour) au lieu de la couleur d'horizon legacy uniforme —
// qui jurait avec le fond analytique à l'horizon. Coût : uniquement les
// pixels de géométrie dont le facteur de brume est significatif.
const float kAerialPi      = 3.14159265358979;       // PI global déclaré plus bas
const float kAerialPlanetR = 6360.0e3;               // rayon planète (m)
const float kAerialAtmoR   = 6420.0e3;               // sommet de l'atmosphère (m)
const vec3  kAerialBetaR   = vec3(5.8e-6, 13.5e-6, 33.1e-6); // diffusion Rayleigh
const float kAerialBetaM   = 21.0e-6;                // diffusion Mie
const float kAerialHR      = 8000.0;                 // hauteur d'échelle Rayleigh (m)
const float kAerialHM      = 1200.0;                 // hauteur d'échelle Mie (m)

// Distance de o (relatif au centre planète) à la sphère de rayon r le long
// de d ; négatif si pas d'intersection avant (copie de sky.frag).
float AerialRaySphereFar(vec3 o, vec3 d, float r)
{
    float b = dot(o, d);
    float c = dot(o, o) - r * r;
    float disc = b * b - c;
    if (disc < 0.0) return -1.0;
    return -b + sqrt(disc);
}

// Couleur du ciel analytique juste au-dessus de l'horizon dans la direction
// azimutale de \p viewDir (composante Y clampée vers l'horizon : regarder le
// sol n'a pas de sens atmosphérique — la teinte de convergence du terrain
// lointain est celle du ciel derrière lui). Sortie en radiance HDR, même
// échelle que le ciel écrit par SkyPass (kSunIntensity identique).
// Part de désaturation de la teinte de perspective aérienne (0 = horizon
// analytique pur, 1 = brume grise de même luminance).
const float kAerialHazeDesat = 0.45; // RND-06 (22/12/2026) : 0,7 -> 0,45, brume moins blanche (sky.frag : même valeur)

vec3 AerialAnalyticHorizon(vec3 viewDir, vec3 sunDir)
{
    vec3 o = vec3(0.0, kAerialPlanetR + 200.0, 0.0);
    vec3 d = normalize(vec3(viewDir.x, clamp(viewDir.y, 0.015, 0.25), viewDir.z));
    float tMax = AerialRaySphereFar(o, d, kAerialAtmoR);
    if (tMax <= 0.0) return vec3(0.0015, 0.002, 0.0045);

    float mu = dot(d, sunDir);
    float phaseR = 3.0 / (16.0 * kAerialPi) * (1.0 + mu * mu);
    const float g = 0.76; // anisotropie Mie (halo autour du soleil)
    float phaseM = 3.0 / (8.0 * kAerialPi) * ((1.0 - g * g) * (1.0 + mu * mu))
        / ((2.0 + g * g) * pow(1.0 + g * g - 2.0 * g * mu, 1.5));

    const int kSteps      = 4;
    const int kLightSteps = 2;
    float dt = tMax / float(kSteps);
    float t  = 0.5 * dt;
    vec3  sumR = vec3(0.0);
    vec3  sumM = vec3(0.0);
    float odR = 0.0;
    float odM = 0.0;
    for (int i = 0; i < kSteps; ++i)
    {
        vec3 p = o + d * t;
        float h = max(length(p) - kAerialPlanetR, 0.0);
        float dR = exp(-h / kAerialHR) * dt;
        float dM = exp(-h / kAerialHM) * dt;
        odR += dR;
        odM += dM;
        float tSun = AerialRaySphereFar(p, sunDir, kAerialAtmoR);
        float sdt = tSun / float(kLightSteps);
        float st = 0.5 * sdt;
        float sOdR = 0.0;
        float sOdM = 0.0;
        bool inShadow = (tSun <= 0.0);
        for (int j = 0; j < kLightSteps && !inShadow; ++j)
        {
            vec3 sp = p + sunDir * st;
            float sh = length(sp) - kAerialPlanetR;
            if (sh < 0.0) { inShadow = true; break; }
            sOdR += exp(-sh / kAerialHR) * sdt;
            sOdM += exp(-sh / kAerialHM) * sdt;
            st += sdt;
        }
        if (!inShadow)
        {
            vec3 tau = kAerialBetaR * (odR + sOdR) + vec3(kAerialBetaM * 1.1) * (odM + sOdM);
            vec3 att = exp(-tau);
            sumR += att * dR;
            sumM += att * dM;
        }
        t += dt;
    }
    const float kSunIntensity = 20.0;
    vec3 col = kSunIntensity * (sumR * kAerialBetaR * phaseR + sumM * vec3(kAerialBetaM) * phaseM);
    // Plancher nocturne aligné sur sky.frag (jamais le noir absolu).
    return max(col, vec3(0.0015, 0.002, 0.0045));
}

// ---- Constants --------------------------------------------------------------
const float PI       = 3.14159265358979323846;
const float kMinRgh  = 0.04; // prevent mirror-flat specular artefacts
const float kDielF0  = 0.04; // base reflectance for non-metals

// ---- PBR BRDF functions (UE4-style) ----------------------------------------

/// GGX Normal Distribution Function.
float D_GGX(float NdotH, float roughness)
{
    float a  = roughness * roughness;
    float a2 = a * a;
    float d  = (NdotH * NdotH) * (a2 - 1.0) + 1.0;
    return a2 / max(PI * d * d, 1e-7);
}

/// Schlick-GGX geometry term for a single direction.
float G_SchlickGGX(float NdotV, float roughness)
{
    float r = roughness + 1.0;
    float k = (r * r) / 8.0;
    return NdotV / max(NdotV * (1.0 - k) + k, 1e-7);
}

/// Smith geometry function (view + light).
float G_Smith(float NdotV, float NdotL, float roughness)
{
    return G_SchlickGGX(NdotV, roughness) * G_SchlickGGX(NdotL, roughness);
}

/// Fresnel-Schlick approximation.
vec3 F_Schlick(float cosTheta, vec3 F0)
{
    return F0 + (1.0 - F0) * pow(max(1.0 - cosTheta, 0.0), 5.0);
}

// Atténuation UE4 « windowed inverse square » : ~1/d² près de la source, fond à 0
// à d=r (coupure nette, cohérente avec le skip dist>radius).
// Garde HDR (03/12/2026) : un pixel NaN ou infini (reflet spéculaire hors de la
// plage du R16F, typiquement un cristal lisse près d'une lumière ponctuelle)
// était étalé par la chaîne de bloom en grands carrés blancs arrondis
// (« taches blanches » de l'Oracle). NaN -> 0, puis borné à kHdrMax.
const float kHdrMax = 30000.0;
vec3 SanitizeHdr(vec3 c)
{
    c = mix(c, vec3(0.0), isnan(c));
    return clamp(c, vec3(0.0), vec3(kHdrMax));
}

float PointAtten(float d, float r)
{
    float f = d / max(r, 1e-4);
    float w = clamp(1.0 - f * f * f * f, 0.0, 1.0); // 1 - (d/r)^4, saturé
    return (w * w) / (d * d + 1.0);
}

// CSM — lit la profondeur stockée dans la cascade i à l'UV donné. Index CONSTANT
// (switch) pour éviter l'indexation dynamique non-uniforme d'un sampler array.
float SampleShadowDepth(int i, vec2 uv)
{
    if (i == 0) return texture(uShadowMaps[0], uv).r;
    if (i == 1) return texture(uShadowMaps[1], uv).r;
    if (i == 2) return texture(uShadowMaps[2], uv).r;
    return texture(uShadowMaps[3], uv).r;
}

// Rendu naturel (12/12/2026) — bruit de gradient entrelacé (Jimenez 2014), décalé
// à chaque frame : la rotation des motifs d'échantillonnage change d'une frame à
// l'autre et le TAA lisse le grain.
float InterleavedGradientNoise(vec2 pixel)
{
    pixel += 5.588238 * mod(uShadow.softParams.w, 64.0);
    return fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715))));
}

// Disque de Poisson (16 points dans le disque unité).
const vec2 kPoisson[16] = vec2[16](
    vec2(-0.94201624, -0.39906216), vec2( 0.94558609, -0.76890725),
    vec2(-0.09418410, -0.92938870), vec2( 0.34495938,  0.29387760),
    vec2(-0.91588581,  0.45771432), vec2(-0.81544232, -0.87912464),
    vec2(-0.38277543,  0.27676845), vec2( 0.97484398,  0.75648379),
    vec2( 0.44323325, -0.97511554), vec2( 0.53742981, -0.47373420),
    vec2(-0.26496911, -0.41893023), vec2( 0.79197514,  0.19090188),
    vec2(-0.24188840,  0.99706507), vec2(-0.81409955,  0.91437590),
    vec2( 0.19984126,  0.78641367), vec2( 0.14383161, -0.14100790));

// Pénombre maximale (texels) et distance de recherche des occulteurs (m) du PCSS.
const float kPcssMaxFilterTexels = 7.0;
const float kPcssSearchDistanceM = 18.0;

// CSM — visibilité du soleil. Sélectionne la première cascade i (0→3) où P se
// projette dans [0,1]² (UV) et [0,1] (profondeur) [containment]. Hors de toutes
// -> éclairé (1.0). Compare manuel sur profondeur Vulkan [0,1] (cf.
// volumetric_fog.frag) ; biais slope-scaled.
// Rendu naturel (12/12/2026) — ombres douces à pénombre variable (PCSS) : la
// pénombre s'élargit avec la distance à l'occulteur (nette au pied d'un arbre, floue
// au bout de son ombre), comme sous un vrai soleil. Cascades 0 à 2 seulement ; la
// cascade 3 (lointaine) et le mode historique (softParams.x = 0) gardent le PCF 3×3.
// \param P     Position monde du fragment.
// \param NdotL normale·soleil (>=0), pour le biais.
// \return [0,1] : 1 = éclairé, 0 = ombré.
float ShadowVisibility(vec3 P, float NdotL)
{
    float texel = uShadow.shadowParams.y;
    float bias  = max(uShadow.shadowParams.z,
                      uShadow.shadowParams.w * (1.0 - NdotL));

    for (int i = 0; i < 4; ++i)
    {
        vec4 clip = uShadow.lightViewProj[i] * vec4(P, 1.0);
        if (clip.w <= 0.0) continue;
        vec3 ndc = clip.xyz / clip.w;
        vec2 uv  = ndc.xy * 0.5 + 0.5;   // [-1,1] -> [0,1]
        float refDepth = ndc.z;          // profondeur Vulkan, déjà [0,1]

        if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0 ||
            refDepth < 0.0 || refDepth > 1.0)
            continue; // pas dans cette cascade -> essaie la suivante

        if (uShadow.softParams.x > 0.5 && i < 3)
        {
            // Échelles monde de la cascade (projection orthographique) : mètres par
            // unité d'UV (ligne 0) et par unité de profondeur (ligne 2).
            mat4  m = uShadow.lightViewProj[i];
            float worldPerUv    = 2.0 / max(length(vec3(m[0][0], m[1][0], m[2][0])), 1e-6);
            float worldPerDepth = 1.0 / max(length(vec3(m[0][2], m[1][2], m[2][2])), 1e-6);
            float lightSize     = uShadow.softParams.y;

            float angle = InterleavedGradientNoise(gl_FragCoord.xy) * 6.2831853;
            mat2  rot   = mat2(cos(angle), sin(angle), -sin(angle), cos(angle));

            // 1) Recherche des occulteurs (profondeur moyenne).
            float searchUv = clamp(lightSize * kPcssSearchDistanceM / worldPerUv,
                                   2.0 * texel, kPcssMaxFilterTexels * texel);
            float blockerSum = 0.0;
            float blockerCount = 0.0;
            for (int k = 0; k < 16; k += 2)
            {
                float occ = SampleShadowDepth(i, uv + rot * kPoisson[k] * searchUv);
                if (occ < refDepth - bias) { blockerSum += occ; blockerCount += 1.0; }
            }
            if (blockerCount < 0.5)
                return 1.0; // aucun occulteur : plein soleil

            // 2) Pénombre (m) = distance à l'occulteur × taille apparente du soleil.
            float blockerDepth = blockerSum / blockerCount;
            float penumbraM = max(refDepth - blockerDepth, 0.0) * worldPerDepth * lightSize;
            float filterUv  = clamp(penumbraM / worldPerUv, texel, kPcssMaxFilterTexels * texel);
            // Biais élargi avec le filtre (évite l'acné sur les pentes).
            float filterTexels = filterUv / max(texel, 1e-8);
            float biasF = bias * mix(1.0, 2.0, clamp((filterTexels - 1.0) / 6.0, 0.0, 1.0));

            // 3) Filtrage (16 points de Poisson tournés).
            float vis = 0.0;
            for (int k = 0; k < 16; ++k)
            {
                float occ = SampleShadowDepth(i, uv + rot * kPoisson[k] * filterUv);
                vis += (refDepth - biasF <= occ) ? 1.0 : 0.0;
            }
            return vis / 16.0;
        }

        float vis = 0.0;
        for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx)
        {
            vec2  off = vec2(float(dx), float(dy)) * texel;
            float occ = SampleShadowDepth(i, uv + off);
            vis += (refDepth - bias <= occ) ? 1.0 : 0.0;
        }
        return vis / 9.0;
    }
    return 1.0; // hors de toutes les cascades -> éclairé
}

// Rendu naturel (12/12/2026) — ombres de contact en espace écran : marche courte du
// pixel vers le soleil dans le tampon de profondeur. Ancre les personnages, pieds de
// meubles, cailloux et herbes au sol, détails trop fins pour les cascades.
// \param P     Position monde du fragment.
// \param L     Direction vers le soleil (unitaire).
// \param camDist Distance caméra -> P (m).
// \return [0,1] : 1 = éclairé, 0 = ombré.
float ContactShadow(vec3 P, vec3 L, vec3 N, float camDist)
{
    float lengthM = uShadow.softParams.z;
    if (lengthM <= 0.0 || camDist > 50.0)
        return 1.0;
    // Playtest 17/12/2026 : marche allongée à 2,4 m (ombre du personnage entière, corps et
    // tête, et plus seulement les jambes) ; 20 pas gardent un pas d'environ 12 cm.
    const int kSteps = 20;
    float stepM  = lengthM / float(kSteps);
    float jitter = InterleavedGradientNoise(gl_FragCoord.xy + vec2(17.0, 31.0));
    // Départ décollé de la surface (évite l'auto-ombrage). Playtest du 17/12/2026 (soir,
    // « marches sombres sur les falaises ») : sur un relief à facettes, la marche heurtait la
    // facette voisine et traçait des bandes sombres ; le départ est aussi décollé le long de la
    // normale, et une surface face au soleil en rasant (NdotL faible) n'est plus testée.
    if (dot(N, L) < 0.12)
        return 1.0;
    vec3  start = P + N * (0.05 + 0.004 * camDist) + L * (0.02 + 0.002 * camDist);
    float occluded = 0.0;
    for (int s = 0; s < kSteps; ++s)
    {
        vec3 Q = start + L * (stepM * (float(s) + jitter));
        vec4 clip = uShadow.viewProj * vec4(Q, 1.0);
        if (clip.w <= 1e-4) break;
        vec3 ndc = clip.xyz / clip.w;
        vec2 uv = ndc.xy * 0.5 + 0.5;
        if (uv.x <= 0.0 || uv.x >= 1.0 || uv.y <= 0.0 || uv.y >= 1.0) break;
        float sceneDepth = texture(depthTex, uv).r;
        if (sceneDepth >= 1.0 || sceneDepth >= ndc.z) continue; // rien devant le point
        // Épaisseur : l'occulteur doit être juste devant le point (pas un mur lointain).
        vec4 sp = pc.invVP * vec4(ndc.xy, sceneDepth, 1.0);
        sp /= sp.w;
        float dq = length(Q - pc.cameraPos.xyz);
        float ds = length(sp.xyz - pc.cameraPos.xyz);
        float thickness = 0.25 + 0.01 * dq;
        if (dq - ds > 0.03 && dq - ds < thickness) { occluded = 1.0; break; }
    }
    // Fondu avec la distance (le tampon de profondeur perd en précision au loin).
    float fade = 1.0 - smoothstep(30.0, 50.0, camDist);
    return 1.0 - occluded * fade * 0.85;
}

// ---- Main -------------------------------------------------------------------
void main()
{
    // ---- Sample GBuffer ------------------------------------------------
    vec4  baseAlbedo = texture(gbufA, inUV);
    vec4  decalOverlay = texture(decalOverlayTex, inUV);
    vec3  albedo    = baseAlbedo.rgb; // décals ajoutés plus bas, par-dessus la neige
    vec4  gbufBfull = texture(gbufB, inUV);
    vec3  gbufBsamp = gbufBfull.rgb;
    // Rendu naturel (12/12/2026) — classe de surface (2 bits d'alpha de GBufferB) :
    // 3 ou 0 = standard, 2 = feuillage (translucide), 1 = peau (diffusion).
    int   surfaceClass = int(gbufBfull.a * 3.0 + 0.5);
    vec3  normalW   = normalize(gbufBsamp * 2.0 - 1.0);     // decode [0,1]->[-1,1]
    vec4  orm       = texture(gbufC, inUV);
    float ao_tex    = orm.r;   // AO from ORM texture
    float ao_ssao   = texture(ssaoTex, inUV).r;  // M06.4: screen-space AO
    float ao_final  = ao_ssao * ao_tex;          // M06.4: combine for ambient
    float roughness = max(orm.g, kMinRgh);
    float metallic  = orm.b;
    float depth     = texture(depthTex, inUV).r;

    // ---- Sky / empty fragments (depth == 1.0 means no geometry) --------
    // Phase 5 Lunar (PR #561 fix Concern 3) : si SkyPass est ready
    // (signale par pc.skyColor.w >= 0.5), il a dessine le ciel
    // procedural + disque lunaire dans GBufferA dans le render pass
    // loadOp=LOAD du GeometryPass, uniquement la ou depth==1.0
    // (depthTest=LESS_OR_EQUAL avec gl_Position.z=1.0). On passe alors
    // GBufferA tel quel au scene color HDR sans re-eclairage. Sinon
    // (SkyPass.Init a echoue ou shaders absents au boot) on garde le
    // fallback flat skyColor pilote par DayNightCycle pour ne pas
    // casser le rendu jour/nuit.
    if (depth >= 1.0)
    {
        vec3 skyOut = (pc.skyColor.w >= 0.5) ? baseAlbedo.rgb : pc.skyColor.rgb;
        // METEO.2 — ciel couvert : cache soleil, lune et étoiles (les nuages passent devant).
        skyOut = mix(skyOut, uWeather.sky.rgb, uWeather.sky.a);
        if (uWeather.mist.x + uWeather.mist.z > 0.003)
        {
            vec4 farPoint = pc.invVP * vec4(inUV * 2.0 - 1.0, 1.0, 1.0);
            vec3 skyDir = normalize(farPoint.xyz / farPoint.w - pc.cameraPos.xyz);
            skyOut = mix(skyOut, uWeather.mistColor.rgb, GroundMist(pc.cameraPos.xyz, skyDir, 170.0));
        }
        outSceneColorHDR = vec4(skyOut, 1.0);
        return;
    }

    // ---- Reconstruct world-space position from depth -------------------
    // NDC xy in [-1,+1]; depth in [0,1] (Vulkan convention).
    vec2  ndcXY  = inUV * 2.0 - 1.0;
    vec4  posClip  = vec4(ndcXY, depth, 1.0);
    vec4  posWorld = pc.invVP * posClip;
    posWorld      /= posWorld.w;
    vec3  P        = posWorld.xyz;

    // ---- METEO.2 — neige au sol et flaques -------------------------------
    // Les personnages, animaux et bateaux (classe « peau », 1) bougent : ni neige ni flaque.
    // L'alpha de la scène transmet le résultat à ssr.frag : [0, 1] = exposition à la pluie,
    // ]1, 2] = 1 + flaque, négatif = neige. Sans météo : 1.
    float zoneDk = AmbianceZoneDarkness(P);
    float weatherA = 1.0;
    float exposure = 1.0;
    float snowShare = 0.0; // part de neige due à l'altitude de CE point, pas à celle du joueur
    if (uWeather.ground.y > 0.5)
    {
        exposure = SkyExposure(P) * (1.0 - smoothstep(0.78, 0.88, zoneDk));
        snowShare = smoothstep(uWeather.snow.z - uWeather.snow.w, uWeather.snow.z + uWeather.snow.w, P.y);
        weatherA = exposure * (1.0 - snowShare); // là où il neige, le sol n'est pas mouillé
    }
    if (uWeather.ground.y > 0.5 && surfaceClass != 1)
    {
        vec2  Q = P.xz + uWeather.ground.zw;
        float cover = max(uWeather.snow.x, uWeather.snow.y * snowShare);
        float snow = 0.0;
        if (cover > 0.003 && orm.a > 0.99) // pas sur la lave
        {
            // D'abord des plaques (motif de quelques mètres), puis tout le décor ; la neige tient
            // sur ce qui regarde le ciel, et un peu partout dans les feuillages et les herbes.
            float pattern = WeatherNoise(Q * 0.28) * 0.65 + WeatherNoise(Q * 1.4) * 0.35;
            snow = smoothstep(0.0, 0.22, cover * 1.22 - pattern) * exposure;
            snow *= surfaceClass == 2 ? 0.30 + 0.60 * smoothstep(-0.2, 0.7, normalW.y)
                                      : smoothstep(0.35, 0.70, normalW.y + 0.12 * (pattern - 0.5));
        }
        if (snow > 0.003)
        {
            vec2 foot = surfaceClass == 2 ? vec2(0.0) : SnowPrintAt(P) * snow;
            vec3 snowColor = mix(vec3(0.76, 0.80, 0.87), vec3(0.84, 0.87, 0.91), WeatherNoise(Q * 5.0));
            snowColor *= 1.0 - 0.45 * foot.x + 0.10 * foot.y;
            float k = snow * (1.0 - 0.22 * foot.x);
            albedo    = mix(albedo, snowColor, k);
            roughness = mix(roughness, 0.78, k);
            metallic *= 1.0 - k;
            ao_final  = mix(ao_final, ao_ssao, 0.5 * k) * (1.0 - 0.35 * foot.x);
            normalW   = normalize(mix(normalW, vec3(0.0, 1.0, 0.0), 0.45 * k));
            weatherA  = -k;
        }
        else if (uWeather.ground.x > 0.01 && surfaceClass != 2)
        {
            // Flaques : d'abord rares, de plus en plus larges quand le sol est détrempé.
            float level = mix(0.80, 0.59, smoothstep(0.15, 0.95, uWeather.ground.x));
            float hollow = WeatherNoise(Q * 0.37 + 17.0) * 0.68 + WeatherNoise(Q * 1.3) * 0.32;
            float puddle = smoothstep(level, level + 0.07, hollow) * smoothstep(0.86, 0.96, normalW.y)
                * smoothstep(0.8, 1.0, exposure * (1.0 - snowShare)) * (1.0 - metallic);
            if (puddle > 0.01) weatherA = 1.0 + puddle;
        }
    }
    albedo = mix(albedo, decalOverlay.rgb, decalOverlay.a);

    // ---- Shading vectors -----------------------------------------------
    vec3  V  = normalize(pc.cameraPos.xyz - P);   // view direction
    vec3  L  = normalize(pc.lightDir.xyz);         // toward light
    vec3  H  = normalize(V + L);                   // half vector

    float NdotL = max(dot(normalW, L), 0.0);
    float NdotV = max(dot(normalW, V), 0.0001);   // avoid division by zero
    float NdotH = max(dot(normalW, H), 0.0);
    float VdotH = max(dot(V,       H), 0.0);

    // ---- Cook-Torrance specular BRDF -----------------------------------
    // F0: interpolate between dielectric base (0.04) and metallic (albedo-tinted).
    vec3  F0 = mix(vec3(kDielF0), albedo, metallic);

    float D  = D_GGX(NdotH, roughness);
    float G  = G_Smith(NdotV, NdotL, roughness);
    vec3  F  = F_Schlick(VdotH, F0);

    // kD = (1 - kS) * (1 - metallic). M05.4 spec.
    vec3  kS = F;
    vec3  kD = (1.0 - kS) * (1.0 - metallic);

    // Specular lobe: DGF / (4 * NdotV * NdotL).
    vec3  specular = (D * G * F) / max(4.0 * NdotV * NdotL, 1e-7);

    // Diffuse lobe: Lambertian.
    vec3  diffuse  = kD * albedo / PI;

    // ---- Direct lighting contribution ----------------------------------
    // CSM — atténue le SEUL soleil direct par les ombres cascades. Ambient/IBL/DDGI
    // non ombrés. Gating : shadowParams.x <= 0.5 (shadows off / maps invalides) -> 1.
    float vis = (uShadow.shadowParams.x > 0.5) ? ShadowVisibility(P, NdotL) : 1.0;
    // Rendu naturel — ombres de contact (pas sur le feuillage : brins trop fins, bruit).
    float camDist = length(pc.cameraPos.xyz - P);
    if (NdotL > 0.0 && vis > 0.01 && surfaceClass != 2)
        vis *= ContactShadow(P, L, normalW, camDist);
    // ORA-47 : soleil (-92 %), ambiant de repli (-75 %) et ciel IBL (-88 %) éteints au pixel
    // dans la zone d'ambiance (mêmes facteurs que l'ancien réglage global côté moteur) ;
    // vis porte aussi la translucidité du feuillage et la diffusion de la peau.
    vis *= 1.0 - 0.92 * zoneDk;
    vec3  Lo = (diffuse + specular) * pc.lightColor.rgb * NdotL * vis;

    // Rendu naturel — feuillage translucide : la lumière traverse les feuilles et les
    // herbes vues à contre-jour (lueur vert-jaune des sous-bois ensoleillés).
    if (surfaceClass == 2 && uShadow.surfaceParams.x > 0.0)
    {
        float back = max(dot(-normalW, L), 0.0);            // soleil sur la face arrière
        float glow = pow(max(dot(V, -L), 0.0), 6.0);        // regard tourné vers le soleil
        float trans = back * 0.6 + glow * 1.4;
        Lo += albedo * vec3(1.0, 1.05, 0.75) * (trans / PI) * uShadow.surfaceParams.x
            * pc.lightColor.rgb * vis;
    }
    // Rendu naturel — peau : diffusion sous la surface approchée (éclairage enveloppant
    // teinté de rouge à la limite ombre/lumière), qui ôte l'aspect plastique.
    if (surfaceClass == 1 && metallic < 0.3 && uShadow.surfaceParams.y > 0.0)
    {
        const float kWrap = 0.5;
        float wrapped = max((dot(normalW, L) + kWrap) / (1.0 + kWrap), 0.0);
        vec3  extra = max(wrapped - NdotL, 0.0) * vec3(1.0, 0.38, 0.25);
        Lo += kD * albedo / PI * extra * uShadow.surfaceParams.y * pc.lightColor.rgb
            * mix(vis, 1.0, 0.3);
    }

    // ---- Point lights (additif, gated count>0, sans ombre) ------------------
    // Même BRDF Cook-Torrance que le soleil (D/G/F réutilisés). Skip si hors du
    // rayon (dist>radius). Atténuation UE4 windowed. count==0 (jour) => sauté.
    if (uPoint.count.x > 0u)
    {
        uint n = min(uPoint.count.x, 64u);
        for (uint i = 0u; i < n; ++i)
        {
            vec3  Lpos   = uPoint.lights[i].posRadius.xyz;
            float radius = uPoint.lights[i].posRadius.w;
            vec3  Lp     = Lpos - P;
            float dist   = length(Lp);
            if (dist > radius) continue;

            vec3  Lp_n = Lp / max(dist, 1e-4);
            vec3  Hp   = normalize(V + Lp_n);
            float NdLp = max(dot(normalW, Lp_n), 0.0);
            if (NdLp <= 0.0) continue;
            float NdHp = max(dot(normalW, Hp), 0.0);
            float VdHp = max(dot(V, Hp), 0.0);

            float Dp = D_GGX(NdHp, roughness);
            float Gp = G_Smith(NdotV, NdLp, roughness);
            vec3  Fp = F_Schlick(VdHp, F0);
            vec3  kSp = Fp;
            vec3  kDp = (1.0 - kSp) * (1.0 - metallic);
            vec3  specp = (Dp * Gp * Fp) / max(4.0 * NdotV * NdLp, 1e-7);
            vec3  diffp = kDp * albedo / PI;

            float atten = PointAtten(dist, radius);
            vec3  radiance = uPoint.lights[i].colorIntensity.rgb
                           * uPoint.lights[i].colorIntensity.a * atten;
            Lo += (diffp + specp) * radiance * NdLp;
        }
    }

    // ---- Ambient: IBL (split-sum diffuse + spec) or fallback constant -------
    vec3  ambient;
    if (pc.useIBL > 0.5)
    {
        // Diffuse IBL: irradiance along N.
        vec3  irrN = texture(irradianceMap, normalW).rgb;
        // Playtest du 17/12/2026 (soir, « la nuit, le personnage est une silhouette noire ») :
        // la nuit, le ciel capturé est presque noir près de l'horizon, et une face verticale
        // (dos du personnage, murs) ne recevait rien. Une face verticale reçoit en réalité
        // environ la moitié de la lumière du ciel : plancher à 45 % de l'irradiance zénithale
        // (sans effet le jour, où l'irradiance horizontale le dépasse déjà).
        vec3  irrUp = texture(irradianceMap, vec3(0.0, 1.0, 0.0)).rgb;
        irrN = max(irrN, irrUp * 0.45 * (1.0 - max(-normalW.y, 0.0))); // pas sous les toits
        // METEO.2 — ciel couvert : lumière grise, le bleu du ciel capturé disparaît.
        irrN = mix(irrN, vec3(dot(irrN, vec3(0.2126, 0.7152, 0.0722))), 0.75 * uWeather.sky.a);
        vec3  diffuseIBL = irrN * albedo * kD;

        // Specular IBL: prefiltered(R, lod) * (F * brdf.x + brdf.y).
        vec3  R = reflect(-V, normalW);
        float lod = roughness * float(textureQueryLevels(prefilterMap) - 1);
        vec3  prefiltered = textureLod(prefilterMap, R, lod).rgb;
        prefiltered = mix(prefiltered, vec3(dot(prefiltered, vec3(0.2126, 0.7152, 0.0722))), 0.75 * uWeather.sky.a);
        vec2  brdfSample  = texture(brdfLut, vec2(NdotV, roughness)).rg;
        vec3  specIBL     = prefiltered * (F * brdfSample.x + brdfSample.y);

        // ORA-25 (playtest 13/12/2026) — zones d'ambiance sombres (salle de l'Oracle,
        // gouffre) : useIBL ∈ [1, 2] porte un facteur d'atténuation de l'IBL
        // (1,0 = pleine lumière du ciel, inchangé ; 1,85 = 15 % de la lumière du ciel).
        // Avant, seul l'ambiant de repli était assombri : sous la voûte, le ciel
        // éclairait encore la salle comme en plein air.
        float iblScale = clamp(2.0 - pc.useIBL, 0.0, 1.0);
        // Playtest RND-05 / ORH-12 (25/12/2026, « image délavée de jour ») : au même endroit de
        // Lhynn, l'image était contrastée tant que l'ambiance de nuit restait active, et gris-vert
        // pâle dès que celle du jour revenait. En plein jour, la part de ciel remplissait trop les
        // ombres, dans une teinte froide : elle est réduite et réchauffée (sol et façades au soleil
        // renvoient une lumière chaude que le ciel capturé ignore). Nul à l'aube, au crépuscule et
        // la nuit ; sans effet sur la Lune (pas de ciel analytique).
        float dayFill = pc.aerialSkyModel >= 0.5 ? smoothstep(0.10, 0.45, pc.aerialSunY) : 0.0;
        diffuseIBL *= mix(vec3(1.0), vec3(0.66, 0.60, 0.53), dayFill);
        specIBL    *= mix(1.0, 0.75, dayFill);
        ambient = (diffuseIBL + specIBL) * ao_final * iblScale * (1.0 - 0.88 * zoneDk);
    }
    else
    {
        ambient = pc.ambientColor.rgb * albedo * ao_final * (1.0 - 0.75 * zoneDk);
    }
    // Playtest ORA-57 (23/12/2026, salle presque noire à 22 h) : une salle CLOSE (assombrissement
    // de zone ≥ 0,88 : Oracle, Échos ; pas le gouffre ni les sous-bois, à ciel ouvert) a sa propre
    // lueur, froide (cristaux), indépendante de l'heure. Plancher et non ajout : de jour, le reste de
    // ciel l'atteint déjà et le rendu ne change pas. Bornes : InteriorEyeAdaptation.h.
    float interiorK = zoneDk * smoothstep(0.78, 0.88, uShadow.ambianceZone.w);
    if (interiorK > 0.0)
    {
        // METEO.1 : la lueur constante est remplacée par la sonde de la salle (torches et cristaux,
        // par direction) ; les reflets montrent la salle, plus le ciel.
        vec3 roomDiffuse = RoomProbe(normalW) * albedo * (1.0 - metallic);
        vec3 roomF = F0 + (max(vec3(1.0 - roughness), F0) - F0) * pow(1.0 - NdotV, 5.0);
        vec3 roomSpec = RoomProbe(reflect(-V, normalW)) * roomF * mix(1.0, 0.35, roughness);
        ambient = mix(ambient, max(ambient * 0.5, (roomDiffuse + roomSpec) * ao_final), interiorK);
    }

    // ---- M45.7 — Terme indirect DDGI dynamique (ADDITIF, gated) --------
    // Quand useDdgi <= 0.5 (DÉFAUT), ce bloc est entièrement sauté : le rendu
    // est STRICTEMENT identique au chemin probes statiques (byte-identique).
    // M45.7b : INTERPOLATION TRILINÉAIRE (8 sondes) + pondération par la normale,
    // DDGI APPROCHÉE sans Chebyshev (pas de ray-tracing/profondeur par sonde). On
    // échantillonne l'irradiance dynamique le long de la normale, modulée par
    // albedo, AO et l'intensité (ddgiAtlas.w).
    if (pc.useDdgi > 0.5)
    {
        vec3 ddgiIrr = ddgiSampleTrilinear(P, normalW);
        ddgiIrr = clamp(ddgiIrr, vec3(0.0), vec3(64.0));
        ambient += ddgiIrr * albedo * ao_final * pc.ddgiAtlas.w;
    }

    // ---- Combine & output HDR ------------------------------------------
    vec3  color = ambient + Lo;

    // ---- v1.0.123 — émission (GBufferC.a = 1 − émission ; 1 pour toutes les
    // géométries sauf la lave des Enfers, terrain.frag). Ajoutée après l'éclairage :
    // la lave brille de jour comme de nuit (pas assombrie par l'ambiance).
    const float kEmissiveIntensity = 6.0;
    color += albedo * (1.0 - orm.a) * kEmissiveIntensity;

    // ---- M45.1 — Perspective aerienne (extinction + inscattering) ------
    // Upgrade du brouillard de distance : zone CLAIRE autour du joueur
    // (< fogStart), puis EXTINCTION EXPONENTIELLE vers une teinte
    // atmospherique. Le joueur n'est PAS noye ; ca ajoute de la profondeur
    // au loin, suit le cycle jour/nuit (base = skyHorizon) et masque la
    // coupe de distance des props (regler fogEnd ~ world.props.cull_distance_m).
    // Teinte = horizon, rechauffee vers le soleil quand on le regarde
    // (inscattering directionnel, sans ray-march — c'est M45.2 qui marchera).
    // Slots : fogStart=cameraPos.w, fogEnd=lightDir.w, density=lightColor.w,
    // inscatter=ambientColor.w. Desactive si fogEnd<=fogStart ou density<=0.
    // Applique UNIQUEMENT aux pixels avec geometrie (le ciel a deja ete ecrit
    // via l'early-return depth>=1.0).
    float fogStart  = pc.cameraPos.w;
    float fogEnd    = pc.lightDir.w;
    float density   = pc.lightColor.w;
    float inscatter = pc.ambientColor.w;
    if (fogEnd > fogStart && density > 0.0)
    {
        float dist = length(pc.cameraPos.xyz - P);
        float d    = max(dist - fogStart, 0.0);
        // MET-14 (02/01/2027) : départ en pente nulle ; le bord de la zone claire se voyait comme
        // une bulle autour du personnage. Écart de moins de 8 m au loin.
        d *= d / (d + 8.0);
        // METEO.3 — brouillard épais irrégulier : des trouées et des pans plus denses qui dérivent.
        if (uWeather.mist.w > 0.003)
            d *= mix(1.0, 0.45 + 1.1 * WeatherNoise((P.xz + uWeather.ground.zw + uWeather.mistDrift.xy) * 0.045), uWeather.mist.w);
        // Extinction exponentielle (transmittance = exp(-d*density)).
        float fog  = 1.0 - exp(-d * density);
        // Filet de securite : garantit l'opacite complete a fogEnd (masquage du
        // cull des props), meme si la densite seule n'y suffit pas. smoothstep
        // reste ~0 pres de fogStart pour laisser l'exponentielle s'exprimer.
        // Playtest RND-06 (22/12/2026, « forte brume blanche ») : le filet ne couvre plus que
        // les 40 derniers pourcents (avant : déjà 50 % de voile à mi-distance du fondu).
        fog = max(fog, smoothstep(mix(fogStart, fogEnd, 0.6), fogEnd, dist));
        // Inscattering directionnel : halo chaud vers le soleil (couleur du
        // soleil = lightColor.rgb). rayDir = direction camera->pixel.
        // Base de teinte (chantier perspective aérienne 2026-07-20) :
        //  - mode analytique (aerialSkyModel=1, config client.sky.analytic) :
        //    ciel analytique évalué DANS LA DIRECTION DU RAYON — le terrain
        //    lointain se fond dans le vrai fond de ciel (couchant orangé côté
        //    soleil, bleu froid à l'opposé). Le halo Mie étant déjà dans la
        //    base, le renfort directionnel legacy est réduit (x0.3) pour ne
        //    pas doubler le halo.
        //  - mode legacy : couleur d'horizon uniforme skyColor.rgb (inchangé).
        vec3  rayDir = normalize(P - pc.cameraPos.xyz);
        float sunAmt = pow(max(dot(rayDir, normalize(pc.lightDir.xyz)), 0.0), kAerialSunExponent) * inscatter;
        vec3  tintBase;
        if (pc.aerialSkyModel >= 0.5)
        {
            // Soleil RÉEL (pas la lune de nuit), comme sky.frag : de nuit, le relief
            // fondu prend la teinte sombre du ciel au lieu d'un horizon de plein jour.
            vec3 aerialSun = vec3(pc.ddgiOrigin.w, pc.aerialSunY, pc.ddgiSpacing.w);
            aerialSun = dot(aerialSun, aerialSun) > 0.25 ? normalize(aerialSun) : normalize(pc.lightDir.xyz);
            tintBase = AerialAnalyticHorizon(rayDir, aerialSun);
            // Brume neutre : l'horizon analytique rasant est très saturé (jaune
            // le matin) alors que le fond réellement visible est surtout la
            // couche nuageuse, claire. Sans désaturation, le relief lointain
            // ressortait en silhouettes jaunes sur le ciel. On garde la teinte
            // de l'heure (luminance) mais à dominante blanc bleuté.
            float hazeLum = dot(tintBase, vec3(0.2126, 0.7152, 0.0722));
            tintBase = mix(tintBase, hazeLum * vec3(0.92, 0.97, 1.06), kAerialHazeDesat);
            // RND-11 (25/12/2026) : soleil à l'horizon, le ciel rasant calculé en 4 pas s'éteint
            // (rouge sombre puis noir). Plancher : la couleur d'horizon du cycle jour / nuit.
            // Même ligne dans sky.frag (DuskFloor) : modifier les deux ensemble.
            tintBase = max(tintBase, pc.skyColor.rgb * 0.35 * (1.0 - smoothstep(0.05, 0.30, aerialSun.y)));
            sunAmt *= 0.3;
        }
        else
        {
            tintBase = pc.skyColor.rgb;
        }
        tintBase = mix(tintBase, uWeather.sky.rgb, uWeather.sky.a); // METEO.2 : même teinte que le ciel couvert
        sunAmt *= 1.0 - uWeather.sky.a;
        vec3  tint   = mix(tintBase, pc.lightColor.rgb, clamp(sunAmt, 0.0, 1.0));
        color = mix(color, tint, fog);
    }
    if (uWeather.mist.x + uWeather.mist.z > 0.003)
    {
        vec3 toP = P - pc.cameraPos.xyz;
        float len = length(toP);
        color = mix(color, uWeather.mistColor.rgb,
            GroundMist(pc.cameraPos.xyz, toP / max(len, 1e-3), len) * (1.0 - smoothstep(0.78, 0.88, zoneDk)));
    }

    outSceneColorHDR = vec4(SanitizeHdr(color), weatherA);
}
