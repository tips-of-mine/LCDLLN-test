#version 450

layout(set=0, binding=0) uniform sampler2D u_sceneColor;
layout(set=0, binding=1) uniform sampler2D u_sceneDepth;
layout(set=0, binding=2) uniform sampler2D u_normalMap;
layout(set=0, binding=3) uniform samplerCube u_skybox;

layout(push_constant) uniform PushConstants {
    mat4  viewProj;
    vec3  cameraPos;
    float timeSeconds;
    vec3  bottomColor;
    float turbidity;
    vec2  flowDirection;
    float flowSpeed;
    float refractionAmount;
    float fresnelPower;
    float reflectionStrength;
    vec2  fogRange;   // RND-09 : début et fin (m) de la brume en altitude (fin <= début : aucune)
} pc;

layout(location = 0) in vec2 vUv;
layout(location = 1) in vec3 vWorldPos;
layout(location = 2) in vec2 vFlowDir;
layout(location = 3) in vec2 vSea;      // EAU.6 : x = profondeur d'eau (m), y = fondu des vagues (0 hors grille de mer)

layout(location = 0) out vec4 fragColor;

vec3 unpackNormal(vec3 n) { return normalize(n * 2.0 - 1.0); }

// Linearise une profondeur [0,1] (Vulkan) en distance approx. le long de l'axe
// camera. Sert a estimer l'EPAISSEUR de colonne d'eau (fond - surface) pour
// l'opacite selon la profondeur. near/far de la projection du jeu
// (Mat4::PerspectiveVulkan) : near=0.1, far=1000 — deduits du viewProj observe
// (row2 = (.,.,-1.0001,-0.1)). d=0 -> near, d=1 -> far (monotone croissant).
float linearizeDepth(float d)
{
    const float NEAR_PLANE = 0.1;
    const float FAR_PLANE  = 1000.0;
    return (NEAR_PLANE * FAR_PLANE) / (FAR_PLANE - d * (FAR_PLANE - NEAR_PLANE));
}

// EAU.4 — Reflet écran (SSR) : marche le long du rayon réfléchi et cherche
// la surface de la scène qu'il traverse. Renvoie la couleur trouvée (rgb) et
// une CONFIANCE (a, 0..1) qui sert à fondre le reflet trouvé avec le ciel.
// Corrige l'ancienne version, cause des reflets « par plaques » :
//  - la profondeur NDC Vulkan est déjà dans [0, 1] ; l'ancien test la
//    remappait (z * 0,5 + 0,5) et comparait des grandeurs incompatibles :
//    certains rayons « touchaient » à tort, leurs voisins non ;
//  - un toucher ou un raté donnait une bascule nette arbre ↔ ciel ;
//  - portée limitée à 16 m (pas fixe de 0,5 m).
// Désormais : distances LINÉAIRES (m), pas croissants (≈ 200 m de portée),
// affinage par dichotomie, et confiance qui s'éteint aux bords de l'écran et
// au bout de la portée → transition douce vers le reflet du ciel.
vec4 ssrTrace(vec3 worldPos, vec3 reflectDir)
{
    const int   kMaxSteps = 40;
    float stepLen = 0.4;
    vec3  prevPos = worldPos;
    vec3  rayPos  = worldPos + reflectDir * 0.1;
    for (int i = 0; i < kMaxSteps; ++i)
    {
        rayPos += reflectDir * stepLen;
        vec4 clip = pc.viewProj * vec4(rayPos, 1.0);
        if (clip.w <= 0.0) break;
        vec3 ndc = clip.xyz / clip.w;
        if (any(lessThan(ndc.xy, vec2(-1.0))) || any(greaterThan(ndc.xy, vec2(1.0))) || ndc.z > 1.0)
            break;
        vec2  uv       = ndc.xy * 0.5 + 0.5;
        float sceneLin = linearizeDepth(texture(u_sceneDepth, uv).r);
        float rayLin   = linearizeDepth(ndc.z);
        float diff     = rayLin - sceneLin;          // > 0 : le rayon est passé derrière la scène
        if (diff > 0.0 && diff < max(0.6, stepLen * 2.0))
        {
            // Affinage : dichotomie entre la position précédente et l'actuelle.
            vec3 lo = prevPos, hi = rayPos;
            for (int k = 0; k < 5; ++k)
            {
                vec3 mid = (lo + hi) * 0.5;
                vec4 c = pc.viewProj * vec4(mid, 1.0);
                vec3 n = c.xyz / c.w;
                vec2 u = n.xy * 0.5 + 0.5;
                if (linearizeDepth(n.z) > linearizeDepth(texture(u_sceneDepth, u).r)) hi = mid; else lo = mid;
            }
            vec4 c = pc.viewProj * vec4(hi, 1.0);
            vec2 hitUv = (c.xy / c.w) * 0.5 + 0.5;
            // Le ciel (profondeur lointaine) n'est pas un « toucher ».
            if (texture(u_sceneDepth, hitUv).r >= 0.9999) break;
            vec2  edge  = smoothstep(vec2(0.0), vec2(0.12), hitUv) * smoothstep(vec2(0.0), vec2(0.12), 1.0 - hitUv);
            float reach = 1.0 - float(i) / float(kMaxSteps);
            float conf  = edge.x * edge.y * smoothstep(0.0, 0.35, reach);
            return vec4(texture(u_sceneColor, hitUv).rgb, conf);
        }
        prevPos = rayPos;
        stepLen *= 1.12;
    }
    return vec4(0.0);
}

// ── EAU.1 — bruit procédural (houle fine, écume) ─────────────────────────────
// Les textures d'eau (normalMap) sont encore des 1x1 muettes : la surface
// recevait des normales plates et l'eau semblait figée. On calcule donc des
// rides en espace MONDE (motif stable quand la caméra bouge), animées dans le
// temps et entraînées par le courant des rivières.
float hash12(vec2 p)
{
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

float valueNoise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    float a = hash12(i);
    float b = hash12(i + vec2(1.0, 0.0));
    float c = hash12(i + vec2(0.0, 1.0));
    float d = hash12(i + vec2(1.0, 1.0));
    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

// Hauteur des rides (sans unité) au point monde p (m) : deux trains de rides
// croisés + bruit, entraînés par `flow` (m, déjà multiplié par le temps).
float rippleHeight(vec2 p, vec2 flow, float t)
{
    vec2 q = p - flow;
    float h = 0.0;
    h += 0.50 * valueNoise(q * 0.35 + vec2(t * 0.11, t * 0.07));
    h += 0.30 * valueNoise(q * 0.90 - vec2(t * 0.17, -t * 0.13));
    h += 0.20 * valueNoise(q * 2.10 + vec2(-t * 0.29, t * 0.23));
    return h;
}

// Normale des rides par différences finies. \param strength pente (0 = plat).
vec3 rippleNormal(vec2 p, vec2 flow, float t, float strength)
{
    const float e = 0.15;
    float h0 = rippleHeight(p, flow, t);
    float hx = rippleHeight(p + vec2(e, 0.0), flow, t);
    float hz = rippleHeight(p + vec2(0.0, e), flow, t);
    return normalize(vec3((h0 - hx) * strength, 1.0, (h0 - hz) * strength));
}

// ── EAU.2 — houle de la mer ──────────────────────────────────────────────────
// Somme de 4 trains de vagues directionnels (longueurs 21, 13, 8 et 5 m) autour
// de la direction du vent \p dir. Renvoie la pente (dérivées x, z) de la
// surface et, dans \p crest, un indicateur 0..1 de crête (sommet de vague) qui
// sert à placer l'écume. Pas de déplacement de géométrie (la nappe de la mer
// n'a que 4 sommets) : la houle se lit par la lumière, les reflets et l'écume.
vec2 swellSlope(vec2 p, vec2 dir, float t, float variety, out float crest)
{
    const float kLen[4]   = float[4](21.0, 13.0, 8.0, 5.0);
    const float kAmp[4]   = float[4](0.55, 0.30, 0.18, 0.10);
    const float kAngle[4] = float[4](0.0, 0.45, -0.60, 1.10);
    vec2 slope = vec2(0.0);
    float h = 0.0;
    // Playtest du 17/12/2026 (soir, « les vagues sont des rayures régulières ») : les fronts
    // sont tordus par un bruit lent (± 4 m) et chaque train a une force qui varie d'une zone à
    // l'autre (groupes de vagues) : plus de lignes parallèles répétées à l'infini. \p variety
    // (0..1) : nul sur la grille de mer près du joueur, dont la surface est soulevée par
    // water.vert avec les fronts droits (l'éclairage doit suivre la géométrie).
    vec2 warp = vec2(valueNoise(p * 0.021 + vec2(t * 0.013, 0.0)), valueNoise(p * 0.021 + vec2(37.0, -t * 0.011))) - 0.5;
    vec2 pw = p + warp * 8.0 * variety;
    for (int i = 0; i < 4; ++i)
    {
        float a = kAngle[i];
        vec2 d = normalize(vec2(dir.x * cos(a) - dir.y * sin(a), dir.x * sin(a) + dir.y * cos(a)));
        float k = 6.2831853 / kLen[i];
        float c = sqrt(9.81 / k);                 // vitesse de phase (eau profonde)
        float ph = k * dot(d, pw) - k * c * t;
        float group = mix(1.0, 0.45 + 1.1 * valueNoise(p * (0.012 + 0.006 * float(i)) + vec2(float(i) * 17.3, t * 0.02)), variety);
        // Profil légèrement pointu (crêtes plus étroites que les creux).
        float s = sin(ph);
        h += kAmp[i] * group * (s * 0.5 + 0.5);
        slope += d * (kAmp[i] * group * k * cos(ph));
    }
    crest = clamp(h / 1.13, 0.0, 1.0);
    return slope;
}

// ── EAU.6 — mer près du joueur (grille soulevée par water.vert) ─────────────
// Mêmes constantes que water.vert / SeaSwell.h (parité).
const float kSeaSwellReferenceAmplitudeM = 0.35;  // amplitude qui donne l'éclairage EAU.2 d'origine
const float kSeaSurfPeriodS       = 9.0;
const float kSeaSurfPhasePerMeter = 0.9;
const float kSeaSurfZoneDepthM    = 2.5;

float seaSwellDepthScale(float depthM) { return smoothstep(0.2, 5.0, depthM); }
float seaSurfPhase(float depthM, float t)
{
    return 6.2831853 * (t / kSeaSurfPeriodS) + kSeaSurfPhasePerMeter * depthM;
}

void main()
{
    vec2 screenUv = gl_FragCoord.xy / vec2(textureSize(u_sceneDepth, 0));

    // ── Occlusion de profondeur (en espace LINEAIRE / metres) ────────────────
    // La passe water dessine dans PostWater SANS depth-attachment : on compare
    // MANUELLEMENT la profondeur du fragment d'eau à la scène opaque, en
    // distances linéaires (bias métrique stable, cf. historique).
    float occluderDepth  = texture(u_sceneDepth, screenUv).r;
    float surfaceDist    = linearizeDepth(gl_FragCoord.z);   // distance camera->surface eau
    float bottomDist     = linearizeDepth(occluderDepth);    // distance camera->fond opaque

    // ── EAU.5 — distance horizontale au rivage (m) ───────────────────────────
    // Le fond vu à travers ce pixel est sur le même rayon caméra que la surface,
    // à la distance (le long de l'axe) bottomDist : profondeur VERTICALE exacte.
    // Distance au rivage ≈ profondeur / pente du fond (pente mesurée d'un pixel
    // à l'autre). L'écume en dépend : avant, elle suivait l'épaisseur d'eau et
    // couvrait des dizaines de mètres sur une rive presque plate.
    // Calculé AVANT le discard : les dérivées écran exigent des voisins actifs.
    vec3  bottomPos   = pc.cameraPos + (vWorldPos - pc.cameraPos) * (bottomDist / max(surfaceDist, 1e-3));
    float depthV      = max(0.0, vWorldPos.y - bottomPos.y);
    vec2  dDepth      = vec2(dFdx(depthV), dFdy(depthV));
    vec2  dPx         = dFdx(vWorldPos.xz);
    vec2  dPy         = dFdy(vWorldPos.xz);
    float det         = dPx.x * dPy.y - dPx.y * dPy.x;
    // Gradient de la profondeur dans le plan (x, z) : système 2×2 des dérivées écran.
    vec2  gradDepth   = abs(det) > 1e-8
        ? vec2(dDepth.x * dPy.y - dDepth.y * dPx.y, dDepth.y * dPx.x - dDepth.x * dPy.x) / det
        : vec2(0.0);
    float bedSlope    = clamp(length(gradDepth), 0.03, 3.0);
    float shoreDist   = depthV / bedSlope;

    // Bord ADOUCI (anti-crawl TAA) sur ~0.20 m.
    float edge = smoothstep(surfaceDist - 0.20, surfaceDist - 0.02, bottomDist);
    if (edge <= 0.001)
        discard;   // entierement occulte (joueur/terrain devant) : rien a dessiner

    // ── EAU.2 — trois sortes d'eau ───────────────────────────────────────────
    // Rivière : direction de courant par sommet (vFlowDir).
    // Mer     : flowSpeed < 0 (convention WaterPass : |flowSpeed| = force de la
    //           houle, flowDirection = direction du vent).
    // Lac     : le reste — eau calme, rides légères.
    bool isRiver = length(vFlowDir) > 0.001;
    bool isSea   = !isRiver && pc.flowSpeed < -0.001;
    float t = pc.timeSeconds;
    vec2 flowEff = isRiver ? normalize(vFlowDir) : pc.flowDirection;
    // Rivière : le motif est entraîné ~2,5 fois plus vite que la vitesse
    // nominale pour que le courant se lise bien à l'écran.
    vec2 flow = isRiver ? flowEff * pc.flowSpeed * 2.5 * t : vec2(0.0);

    // Au loin, les détails plus petits qu'un pixel scintilleraient : atténués.
    float distFade = 1.0 / (1.0 + surfaceDist * 0.025);

    // ── Normales : texture (si un jour fournie) + rides procédurales ─────────
    vec2 uv1 = vUv * 8.0  + flow;
    vec2 uv2 = vUv * 16.0 - flow * 0.5;
    vec3 n1 = unpackNormal(texture(u_normalMap, uv1).xyz);
    vec3 n2 = unpackNormal(texture(u_normalMap, uv2).xyz);
    vec3 nTex = normalize(n1 + n2);

    vec2 ripP = vWorldPos.xz;
    float rippleStrength = 0.45;                  // lac : presque lisse
    if (isRiver)
    {
        // Rides étirées dans le sens du courant (filets d'eau).
        vec2 side = vec2(-flowEff.y, flowEff.x);
        ripP = vec2(dot(vWorldPos.xz, side) * 1.8, dot(vWorldPos.xz, flowEff) * 0.6);
        flow = vec2(0.0, pc.flowSpeed * 2.5 * t * 0.6);  // même entraînement, repère du courant
        rippleStrength = 1.6;
    }
    else if (isSea)
        rippleStrength = 1.1;                     // MER-02 (20/12/2026) : clapot plus marqué (0,8 avant)
    vec3 nRip = rippleNormal(ripP, flow, t, rippleStrength * distFade);
    vec2 slope = vec2(nRip.x, nRip.z) + nTex.xz * 0.5;

    float crest = 0.0;
    // EAU.6 : |flowSpeed| est l'amplitude de la houle en mètres ; à l'amplitude
    // de référence l'éclairage de la houle est celui d'EAU.2 (inchangé).
    float swellAmp = clamp(-pc.flowSpeed / kSeaSwellReferenceAmplitudeM, 0.0, 3.0);
    // EAU.6 : sur la grille de mer, la houle s'éteint en eau peu profonde
    // (comme la surface soulevée par water.vert) ; inchangé au large.
    bool  onSeaGrid = isSea && vSea.y > 0.0;
    float shoalK    = onSeaGrid ? mix(1.0, seaSwellDepthScale(vSea.x), vSea.y) : 1.0;
    if (isSea)
    {
        // Houle : direction du vent, force = amplitude relative.
        vec2 windDir = length(pc.flowDirection) > 0.001 ? normalize(pc.flowDirection) : vec2(1.0, 0.0);
        // Playtest MER-02 (20/12/2026, « des rayures régulières » vues du haut des falaises) : la
        // grille près du joueur gardait des fronts droits (variety 0). L'éclairage tord désormais
        // les fronts partout (variety ≥ 0,7) ; la houle soulevée par water.vert est faible
        // (0,35 m), l'écart avec la géométrie ne se voit pas.
        vec2 sw = swellSlope(vWorldPos.xz, windDir, t, onSeaGrid ? max(0.7, 1.0 - vSea.y) : 1.0, crest);
        slope -= sw * swellAmp * shoalK * mix(0.35, 1.0, distFade);
        crest *= shoalK;
    }
    vec3 surfaceN = normalize(vec3(slope.x, 1.0, slope.y));

    vec3 viewDir = normalize(pc.cameraPos - vWorldPos);
    float NdotV  = max(0.0, dot(surfaceN, viewDir));

    // ── Épaisseur de la colonne d'eau traversée (m) ──────────────────────────
    float waterThickness = max(0.0, bottomDist - surfaceDist);

    // ── Réfraction : le fond vu à travers l'eau, déformé par les rides ───────
    // Déformation atténuée près du bord (sinon le sable de la rive « nage »).
    float refrScale = pc.refractionAmount * clamp(waterThickness * 0.8, 0.0, 1.0);
    vec2 refrUv = clamp(screenUv + surfaceN.xz * refrScale, vec2(0.0), vec2(1.0));
    vec3 refr   = texture(u_sceneColor, refrUv).rgb;
    // Playtest MAG-09 (22/12/2026, marais « comme un lagon ») : un lac de turbidité > 0,75 est un
    // marais (générateur, Output.cpp) : eau chargée, fond presque invisible, teinte vert-brun
    // sombre, pas de liseré d'écume. Les autres eaux (0,35 à 0,5) sont inchangées.
    float marsh = (!isRiver && !isSea) ? smoothstep(0.75, 0.88, pc.turbidity) : 0.0;
    refr        = mix(refr, pc.bottomColor, pc.turbidity * mix(0.5, 0.92, marsh));

    // ── EAU.1 — couleur selon la profondeur (aspect « Valheim ») ─────────────
    // Absorption de Beer-Lambert PAR CANAL : le rouge disparaît en premier,
    // puis le vert ; l'eau peu profonde laisse voir le fond teinté turquoise,
    // l'eau profonde tourne au bleu sombre. Valeurs LINÉAIRES (tonemap après).
    vec3 absorb      = vec3(0.45, 0.10, 0.07);            // par mètre
    // Playtest MER-08 (21/12/2026, mer peu profonde turquoise clair autour des îlots, fond de
    // 2 à 6 m) : la mer des Royaumes est une mer froide et chargée ; elle absorbe davantage, le
    // sable du fond ne remonte plus en cyan clair.
    if (isSea)
        absorb = vec3(0.65, 0.24, 0.17);
    vec3 transmitted = refr * exp(-absorb * waterThickness);
    // Playtest MER-01 (20/12/2026, « eau cyan uni, comme une piscine ») : turquoise moins vif,
    // bleu du large plus sombre, et la teinte suit aussi la PROFONDEUR VERTICALE du fond (vue
    // d'en haut, l'épaisseur traversée restait faible et toute l'eau restait turquoise).
    vec3 shallowTint = isSea ? vec3(0.015, 0.11, 0.15)    // MER-08 : vert-bleu sombre (mer froide)
                             : vec3(0.03, 0.22, 0.24);    // turquoise (lacs, lagon)
    // MER-05 (20/12/2026 soir) : bleu du large un peu plus sombre et moins vert.
    vec3 deepTint    = vec3(0.003, 0.020, 0.070);         // bleu profond
    float depthMix   = 1.0 - exp(-max(waterThickness * 0.18, depthV * 0.35)); // 0 bord .. 1 large
    // Playtest du 17/12/2026 (soir, « la mer a partout la même couleur ») : au large, la mer
    // vire au bleu profond avec la distance, même là où le fond mesuré reste proche (pente
    // douce, fond hors de l'écran) ; le turquoise reste près du rivage.
    if (isSea)
        depthMix = max(depthMix, smoothstep(25.0, 350.0, surfaceDist) * 0.9);
    shallowTint = mix(shallowTint, vec3(0.030, 0.040, 0.016), marsh); // MAG-09 : vert-brun
    deepTint    = mix(deepTint, vec3(0.008, 0.012, 0.005), marsh);
    vec3 scatterCol  = mix(shallowTint, deepTint, depthMix);
    // MER-01 : taches de fond (herbiers, sable, roche) qui rompent l'aplat, en eau peu profonde
    // surtout ; motif monde, stable quand la caméra bouge.
    if (!isRiver)
    {
        float bedPatch = valueNoise(vWorldPos.xz * 0.012) * 0.6 + valueNoise(vWorldPos.xz * 0.05 + 13.7) * 0.4;
        scatterCol *= mix(1.0, mix(0.72, 1.15, bedPatch), 1.0 - depthMix * 0.6);
    }
    // ── EAU.3 — éclairage ambiant du ciel ────────────────────────────────────
    // u_skybox = ciel capturé et préfiltré (SpecularPrefilterPass), mis à jour
    // avec l'heure : sa mip la plus floue vers le zénith donne la lumière
    // ambiante. Sans elle, la couleur d'eau était constante et l'eau
    // « brillait » turquoise en pleine nuit. Le ciel du jeu vaut ~0,3–0,6 de
    // luminance le jour : 0,35 sert de référence (lumière 1).
    float skyMaxLod   = float(textureQueryLevels(u_skybox) - 1);
    vec3  ambientSky  = textureLod(u_skybox, vec3(0.0, 1.0, 0.0), skyMaxLod).rgb;
    float ambientLum  = dot(ambientSky, vec3(0.2126, 0.7152, 0.0722));
    float skyLight    = clamp(ambientLum / 0.35, 0.06, 1.3);
    scatterCol *= skyLight;
    // Part de diffusion : quasi nulle au bord (eau claire), forte au large.
    float scatterAmt = clamp(1.0 - exp(-waterThickness * 0.55), 0.0, 1.0);
    if (isSea)
        scatterAmt = max(scatterAmt, smoothstep(15.0, 200.0, surfaceDist));
    vec3 color = mix(transmitted, scatterCol, scatterAmt);

    // ── Reflets (ciel / SSR), Fresnel ────────────────────────────────────────
    // EAU.3 : le ciel réel (nuages, soleil, lune, étoiles) se reflète. Un peu
    // flou (mip 0,6) pour que les rides le brouillent naturellement ; le
    // disque solaire du ciel (HDR > 1) donne les éclats de soleil sur l'eau.
    // Les objets proches (arbres, rives) viennent du SSR (scène à l'écran).
    // EAU.4 : le rayon réfléchi utilise une normale ADOUCIE (rides atténuées de
    // moitié) : sinon chaque ride l'envoie ailleurs et le reflet des arbres se
    // déchire en lambeaux.
    vec3 reflN       = normalize(mix(vec3(0.0, 1.0, 0.0), surfaceN, 0.5));
    vec3 reflectDir  = reflect(-viewDir, reflN);
    reflectDir.y = abs(reflectDir.y);                     // jamais « sous » l'horizon
    // Playtest MER-04 (20/12/2026, « aucun reflet du ciel ni du soleil ») : sur la mer, le ciel
    // se reflète par la normale complète (vagues comprises) et sans flou (mip 0) : le disque
    // solaire du ciel (HDR) éclate en scintillements sur la houle.
    vec3 skyDir = isSea ? reflect(-viewDir, surfaceN) : reflectDir;
    skyDir.y = abs(skyDir.y);
    vec3 skyRefl = textureLod(u_skybox, skyDir, isSea ? 0.0 : min(0.6, skyMaxLod)).rgb;
    vec4 ssr  = ssrTrace(vWorldPos, reflectDir);
    vec3 refl = mix(skyRefl, ssr.rgb, ssr.a);             // fondu continu ciel ↔ scène
    float f = pow(1.0 - NdotV, pc.fresnelPower);
    // Fresnel de l'eau (F0 ≈ 0,02) : même vue d'aplomb, un léger reflet.
    // EAU.4 : plafond 0,65 (miroir moins dur, l'eau garde sa couleur).
    float reflAmt = clamp(0.02 + f * pc.reflectionStrength * 1.4, 0.0, isSea ? 0.75 : 0.65);
    // Playtest MER-05 (20/12/2026 soir, « eau turquoise clair façon lagon, même au large », vue
    // du haut des falaises) : sur la mer, Fresnel de Schlick exact (F0 = 0,02, puissance 5). Vue
    // plongeante, le reflet du ciel clair ne délave plus le bleu profond ; en incidence rasante
    // (vers l'horizon) il reprend le dessus comme sur une vraie mer.
    if (isSea)
        reflAmt = clamp(0.02 + 0.98 * pow(1.0 - NdotV, 5.0), 0.0, 0.75);
    // Playtest MER-03 (20/12/2026, « pas d'horizon, le large se fond dans le ciel ») : au loin, le
    // reflet du ciel pâle est atténué : la mer reste plus sombre que le ciel et l'horizon se lit.
    if (isSea)
        refl *= mix(1.0, 0.72, smoothstep(150.0, 900.0, surfaceDist));
    color = mix(color, refl, reflAmt);
    // MER-04 : éclats du soleil (part HDR du reflet du ciel) sur la houle.
    if (isSea)
        color += max(skyRefl - vec3(1.0), vec3(0.0)) * 0.6 * distFade;
    float fres = clamp(pow(1.0 - NdotV, 3.0), 0.0, 1.0);
    color += vec3(0.05, 0.08, 0.10) * fres * skyLight;    // lisere clair rasant
    // EAU.6 — de nuit, la houle ne se lisait plus (ciel noir = reflets noirs) :
    // les crêtes gardent un faible éclat (clair de lune). Nul de jour : la
    // couleur de la mer en journée est inchangée.
    if (isSea)
    {
        float nightBoost = max(0.30 - skyLight, 0.0);
        color += vec3(0.10, 0.14, 0.16) * nightBoost * (fres * 0.6 + crest * 0.8) * distFade;
    }

    // ── Écume (EAU.1, affinée EAU.2) ─────────────────────────────────────────
    // Rives : bande blanche près du bord, découpée par du bruit et
    // parcourue de lignes de ressac. EAU.2 : bande resserrée (0,7 m au lieu de
    // 1,2 m) — autour d'un objet plongé dans l'eau (jambes, troncs) l'épaisseur
    // vue est faible aussi, et l'ancienne bande les peignait en blanc.
    // EAU.5 : bande limitée en DISTANCE au rivage (≈ 1,8 m ; 4,5 m pour le
    // ressac de la mer), quelle que soit la pente de la rive, ET en profondeur
    // (0,7 m). Les lignes de ressac sont parallèles au rivage (fonction de la
    // distance, plus de l'épaisseur).
    // EAU.6 : lacs CALMES (décision du propriétaire) — plus de lignes de
    // ressac qui défilent ni d'écume qui dérive : seul reste le liseré fixe
    // au ras du bord. Les rides légères dues au vent (rippleNormal) restent.
    bool  isLake    = !isRiver && !isSea;
    float shoreBand = isSea ? 4.5 : 1.8;
    float shore   = (1.0 - smoothstep(0.0, shoreBand, shoreDist)) * (1.0 - smoothstep(0.0, 0.7, depthV));
    float lap     = isLake ? 0.5
                           : 0.5 + 0.5 * sin(shoreDist * 3.5 - t * 1.6 + valueNoise(vWorldPos.xz * 0.6) * 6.0);
    lap = mix(0.5, lap, distFade);
    float tDrift  = isLake ? 0.0 : t;
    float breakup = valueNoise((vWorldPos.xz - flowEff * (isRiver ? pc.flowSpeed * 2.5 * t : 0.0)) * 1.7 + vec2(tDrift * 0.05, -tDrift * 0.04));
    float foam    = shore * smoothstep(0.45, 0.9, lap * 0.6 + breakup * 0.7);
    foam = max(foam, smoothstep(0.85, 1.0, shore) * 0.7); // liseré au ras du bord (~10 cm)
    foam *= 1.0 - 0.9 * marsh; // MAG-09 : eau dormante du marais, pas d'écume
    if (isSea)
    {
        // Moutons : écume sur les crêtes de la houle, en taches irrégulières.
        float caps = smoothstep(0.78, 0.95, crest) * smoothstep(0.55, 0.85, valueNoise(vWorldPos.xz * 0.25 + t * 0.1));
        foam = max(foam, caps * 0.75 * clamp(swellAmp, 0.0, 1.5) * distFade);
    }
    if (onSeaGrid)
    {
        // EAU.6 — vagues de bord, calées sur la montée de l'eau (water.vert) :
        // une bande d'écume naît vers 2,5 m de fond, court vers la plage
        // (~3 s), s'y étale pendant le jet de rive puis laisse une écume
        // résiduelle qui se retire avec l'eau.
        float d     = vSea.x;
        float psi   = seaSurfPhase(d, t);
        float zone  = (1.0 - smoothstep(1.2, kSeaSurfZoneDepthM, d)) * smoothstep(-0.6, -0.1, d);
        float ruffle = smoothstep(0.25, 0.75, valueNoise(vWorldPos.xz * 0.9 + vec2(t * 0.35, -t * 0.2)));
        float breaker  = smoothstep(0.80, 0.98, sin(psi + 0.35));                 // front de la vague
        float residual = smoothstep(0.10, 0.90, sin(psi - 1.0)) * (1.0 - smoothstep(0.3, 1.2, d)) * 0.45;
        float surf  = max(breaker * mix(0.55, 1.0, ruffle), residual * ruffle) * zone * vSea.y * distFade;
        foam = max(foam, surf);
    }
    else if (isRiver)
    {
        // Rivière : traînées d'écume légères qui filent avec le courant.
        float streak = smoothstep(0.72, 0.92, valueNoise((ripP - vec2(0.0, pc.flowSpeed * 2.5 * t * 0.6)) * vec2(0.5, 0.12)));
        foam = max(foam, streak * 0.35 * distFade);
    }
    vec3 foamCol  = vec3(0.85, 0.90, 0.92) * max(skyLight, 0.16);  // EAU.3 : écume sombre la nuit (EAU.6 : plancher 0,16, lisible au clair de lune)
    color = mix(color, foamCol, clamp(foam, 0.0, 1.0) * 0.85);

    // alpha : bord adouci (fondu vers le fond déjà présent dans PostWater).
    // Playtest RND-09 (23/12/2026, mer visible tout autour du relief vu de haut) : en altitude, l'eau
    // s'efface avec la distance comme le relief (même loi que lighting.frag). Le fond de l'image à cet
    // endroit est déjà fondu dans la brume (relief lointain, ou bas du ciel de sky.frag au-delà du
    // relief) : la transparence suffit à raccorder les teintes. Au sol : fin <= début, sans effet.
    float haze = 0.0;
    if (pc.fogRange.y > pc.fogRange.x)
    {
        float dist = length(vWorldPos - pc.cameraPos);
        float span = pc.fogRange.y - pc.fogRange.x;
        haze = 1.0 - exp(-max(dist - pc.fogRange.x, 0.0) * 0.6 / span);
        haze = max(haze, smoothstep(pc.fogRange.x + 0.6 * span, pc.fogRange.y, dist));
    }
    fragColor = vec4(color, edge * (1.0 - haze));
}
