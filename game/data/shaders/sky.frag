#version 450
// M38.1 + Phase 5 Lunar — Sky gradient fragment shader avec disque lunaire procedural.
//
// Implements a Rayleigh-scattering approximation for the sky dome:
//   - Vertical gradient from zenith colour to horizon colour.
//   - Mie-scatter-like glow around the sun disk.
//   - Colours driven by the DayNightCycle CPU system via push constants.
//   - Procedural moon disk with phase-driven shadow (Phase 5 Lunar).
//
// Push constants (144 bytes total):
//   invViewProj      ( 64 bytes, mat4) — inverse view-projection for view direction recovery
//   lightDir         ( 12 bytes, vec3) — normalised direction toward the sun
//   _pad0            (  4 bytes)
//   zenithColor      ( 12 bytes, vec3) — sky colour at the zenith
//   _pad1            (  4 bytes)
//   horizonColor     ( 12 bytes, vec3) — sky colour at the horizon
//   _pad2            (  4 bytes)
//   moonDir          ( 12 bytes, vec3) — direction toward the moon (normalized)
//   moonIntensity    (  4 bytes, float) — 0..1, fade jour/nuit
//   moonPhase        (  4 bytes, float) — 0..15
//   moonIllumination (  4 bytes, float) — 0..1
//   skyModel         (  4 bytes, float) — 0=dégradé legacy, 1=analytique (2026-07-17)
//   _pad3            (  4 bytes)

layout(location = 0) in  vec2 vUV;
layout(location = 0) out vec4 outColor;

layout(push_constant) uniform SkyPC
{
    mat4  invViewProj;       // 64 bytes
    vec3  lightDir;          // direction toward the sun/moon (normalized)
    float _pad0;
    vec3  zenithColor;       // colour at the top of the sky dome
    float _pad1;
    vec3  horizonColor;      // colour at the horizon
    float _pad2;
    vec3  moonDir;           // direction toward the moon (normalized)
    float moonIntensity;     // 0..1, fade jour/nuit
    float moonPhase;         // 0..15
    float moonIllumination;  // 0..1
    float skyModel;          // 0 = dégradé legacy ; 1 = diffusion analytique (2026-07-17) ; 2 = Lune (v1.0.149)
    float _pad3;
    vec4  cameraPos;         // xyz = position monde caméra (reconstruction viewDir) ; w = part de brume sous l'horizon en altitude (RND-09)
} pc;

// -------------------------------------------------------------------------
// Ciel analytique (chantier ciel 2026-07-17) — diffusion simple Rayleigh +
// Mie : ray-march léger (8 échantillons vue × 4 vers le soleil) dans une
// atmosphère exponentielle. Constantes physiques standard (Terre). Donne un
// zénith bleu profond, un horizon blanchi, des levers/couchers orangés et
// une nuit qui tombe naturellement — là où le dégradé 2 couleurs restait
// plat. Sélectionné par pc.skyModel (config client.sky.analytic).
// -------------------------------------------------------------------------
const float kPi       = 3.14159265358979;
const float kPlanetR  = 6360.0e3;               // rayon planète (m)
const float kAtmoR    = 6420.0e3;               // sommet de l'atmosphère (m)
const vec3  kBetaR    = vec3(5.8e-6, 13.5e-6, 33.1e-6); // diffusion Rayleigh
const float kBetaM    = 21.0e-6;                // diffusion Mie
const float kHR       = 8000.0;                 // hauteur d'échelle Rayleigh (m)
const float kHM       = 1200.0;                 // hauteur d'échelle Mie (m)

// Distance de o (relatif au centre planète) à la sphère de rayon r le long
// de d ; négatif si pas d'intersection avant.
float RaySphereFar(vec3 o, vec3 d, float r)
{
    float b = dot(o, d);
    float c = dot(o, o) - r * r;
    float disc = b * b - c;
    if (disc < 0.0) return -1.0;
    return -b + sqrt(disc);
}

vec3 AnalyticSky(vec3 viewDir, vec3 sunDir)
{
    // Caméra posée près du sol : l'altitude jeu (dizaines de mètres) est
    // négligeable devant les hauteurs d'échelle — on fige +200 m.
    vec3 o = vec3(0.0, kPlanetR + 200.0, 0.0);
    // Sous l'horizon on borne le rayon vers le haut : le sol du jeu couvre
    // ces pixels (le ciel n'y est visible qu'en bordure de monde).
    vec3 d = normalize(vec3(viewDir.x, max(viewDir.y, -0.03), viewDir.z));
    float tMax = RaySphereFar(o, d, kAtmoR);
    if (tMax <= 0.0) return vec3(0.0);

    float mu = dot(d, sunDir);
    float phaseR = 3.0 / (16.0 * kPi) * (1.0 + mu * mu);
    const float g = 0.76; // anisotropie Mie (halo autour du soleil)
    float phaseM = 3.0 / (8.0 * kPi) * ((1.0 - g * g) * (1.0 + mu * mu))
        / ((2.0 + g * g) * pow(1.0 + g * g - 2.0 * g * mu, 1.5));

    const int kSteps      = 8;
    const int kLightSteps = 4;
    float dt = tMax / float(kSteps);
    float t  = 0.5 * dt;
    vec3  sumR = vec3(0.0);
    vec3  sumM = vec3(0.0);
    float odR = 0.0; // épaisseur optique cumulée le long de la vue
    float odM = 0.0;
    for (int i = 0; i < kSteps; ++i)
    {
        vec3 p = o + d * t;
        float h = max(length(p) - kPlanetR, 0.0);
        float dR = exp(-h / kHR) * dt;
        float dM = exp(-h / kHM) * dt;
        odR += dR;
        odM += dM;

        // Épaisseur optique vers le soleil (4 échantillons) ; si le rayon
        // soleil traverse le sol, l'échantillon est dans l'ombre de la
        // planète (crépuscule) et ne contribue pas.
        float tSun = RaySphereFar(p, sunDir, kAtmoR);
        float sdt = tSun / float(kLightSteps);
        float st = 0.5 * sdt;
        float sOdR = 0.0;
        float sOdM = 0.0;
        bool inShadow = (tSun <= 0.0);
        for (int j = 0; j < kLightSteps && !inShadow; ++j)
        {
            vec3 sp = p + sunDir * st;
            float sh = length(sp) - kPlanetR;
            if (sh < 0.0) { inShadow = true; break; }
            sOdR += exp(-sh / kHR) * sdt;
            sOdM += exp(-sh / kHM) * sdt;
            st += sdt;
        }
        if (!inShadow)
        {
            vec3 tau = kBetaR * (odR + sOdR) + vec3(kBetaM * 1.1) * (odM + sOdM);
            vec3 att = exp(-tau);
            sumR += att * dR;
            sumM += att * dM;
        }
        t += dt;
    }

    const float kSunIntensity = 20.0;
    vec3 col = kSunIntensity * (sumR * kBetaR * phaseR + sumM * vec3(kBetaM) * phaseM);
    // Playtest RND-04 (21/12/2026, « trait orange à l'horizon » à 10 h) : au ras de l'horizon le
    // rayon traverse des centaines de km d'atmosphère, échantillonnés en 8 pas seulement ; le
    // bleu y est éteint en excès et la bande vire au jaune-orange, même en plein jour. Soleil
    // levé, la bande d'horizon (élévation < 8°) est ramenée vers un blanc bleuté de même
    // luminance ; au lever et au coucher (soleil bas) les teintes chaudes restent.
    float horizonBand = 1.0 - smoothstep(0.0, 0.14, viewDir.y);
    float sunUp = smoothstep(0.08, 0.30, sunDir.y);
    float luma = dot(col, vec3(0.2126, 0.7152, 0.0722));
    col = mix(col, vec3(luma) * vec3(0.90, 0.96, 1.06), horizonBand * sunUp * 0.9);
    // Plancher nocturne : jamais le noir absolu (la lune et le halo restent
    // composés par-dessus, cf. RenderMoonDisk).
    return max(col, vec3(0.0015, 0.002, 0.0045));
}

// -------------------------------------------------------------------------
// RND-09 (23/12/2026) — teinte du relief fondu dans la brume. Copie de
// AerialAnalyticHorizon (lighting.frag) : modifier les deux ensemble, sinon le
// bord du relief redevient visible vu de haut. Évaluée seulement sous l'horizon
// et en altitude.
// -------------------------------------------------------------------------
vec3 AerialHorizon(vec3 viewDir, vec3 sunDir)
{
    vec3 o = vec3(0.0, kPlanetR + 200.0, 0.0);
    vec3 d = normalize(vec3(viewDir.x, clamp(viewDir.y, 0.015, 0.25), viewDir.z));
    float tMax = RaySphereFar(o, d, kAtmoR);
    if (tMax <= 0.0) return vec3(0.0015, 0.002, 0.0045);

    float mu = dot(d, sunDir);
    float phaseR = 3.0 / (16.0 * kPi) * (1.0 + mu * mu);
    const float g = 0.76; // anisotropie Mie (halo autour du soleil)
    float phaseM = 3.0 / (8.0 * kPi) * ((1.0 - g * g) * (1.0 + mu * mu))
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
        float h = max(length(p) - kPlanetR, 0.0);
        float dR = exp(-h / kHR) * dt;
        float dM = exp(-h / kHM) * dt;
        odR += dR;
        odM += dM;
        float tSun = RaySphereFar(p, sunDir, kAtmoR);
        float sdt = tSun / float(kLightSteps);
        float st = 0.5 * sdt;
        float sOdR = 0.0;
        float sOdM = 0.0;
        bool inShadow = (tSun <= 0.0);
        for (int j = 0; j < kLightSteps && !inShadow; ++j)
        {
            vec3 sp = p + sunDir * st;
            float sh = length(sp) - kPlanetR;
            if (sh < 0.0) { inShadow = true; break; }
            sOdR += exp(-sh / kHR) * sdt;
            sOdM += exp(-sh / kHM) * sdt;
            st += sdt;
        }
        if (!inShadow)
        {
            vec3 tau = kBetaR * (odR + sOdR) + vec3(kBetaM * 1.1) * (odM + sOdM);
            vec3 att = exp(-tau);
            sumR += att * dR;
            sumM += att * dM;
        }
        t += dt;
    }
    const float kSunIntensity = 20.0;
    vec3 col = kSunIntensity * (sumR * kBetaR * phaseR + sumM * vec3(kBetaM) * phaseM);
    // Plancher nocturne aligné sur sky.frag (jamais le noir absolu).
    return max(col, vec3(0.0015, 0.002, 0.0045));
}

// -------------------------------------------------------------------------
// Étoiles nocturnes procédurales (chantier ciel 2026-07-18, lot 3).
// Champ d'étoiles par cellules 3D sur la direction de vue : chaque cellule
// tire (hash) une étoile potentielle (~3 % des cellules), avec position,
// magnitude et teinte propres. Fondu piloté par l'élévation du soleil ;
// la lune est composée PAR-DESSUS (RenderMoonDisk appelé après).
// -------------------------------------------------------------------------
float StarHash13(vec3 p)
{
    p = fract(p * 0.1031);
    p += dot(p, p.yzx + 33.33);
    return fract((p.x + p.y) * p.z);
}

// RND-11 (25/12/2026, « rouge sombre et noir étoilé sous l'horizon » au coucher du soleil, vu de
// haut) : plancher du lointain quand le soleil est bas, à la couleur d'horizon du cycle jour /
// nuit. Même formule que la teinte de brume du relief (lighting.frag).
vec3 DuskFloor(vec3 col, float sunY)
{
    return max(col, pc.horizonColor * 0.35 * (1.0 - smoothstep(0.05, 0.30, sunY)));
}

vec3 Stars(vec3 viewDir, float nightFactor)
{
    // RND-11 : pas d'étoile sur le lointain (elles descendaient 3° sous l'horizon).
    nightFactor *= smoothstep(0.0, 0.03, viewDir.y);
    if (nightFactor <= 0.001 || viewDir.y < -0.05) return vec3(0.0);
    // Échelle angulaire : ~220 cellules par unité de direction (étoiles
    // ponctuelles d'environ un quart de degré).
    vec3 sp = viewDir * 220.0;
    vec3 cell = floor(sp);
    float h = StarHash13(cell);
    if (h < 0.97) return vec3(0.0); // ~3 % des cellules sont étoilées

    // Position de l'étoile dans sa cellule (décalage stable par hash).
    vec3 starPos = cell + 0.5 + 0.6 * (vec3(
        StarHash13(cell + 1.7),
        StarHash13(cell + 4.2),
        StarHash13(cell + 9.1)) - 0.5);
    float d = length(sp - starPos);
    // Retour de test 2026-07-20 : rayon resserré 0.7 -> 0.35 (les étoiles
    // occupaient presque toute leur cellule et paraissaient trop grosses).
    // Intensité légèrement remontée (0.6 -> 0.7) pour compenser la surface
    // réduite et garder des points bien visibles.
    float star = smoothstep(0.35, 0.0, d);

    // Magnitude et teinte variables (blanc bleuté -> blanc chaud).
    float mag  = 0.35 + 0.65 * StarHash13(cell + 2.3);
    float tint = StarHash13(cell + 5.5);
    vec3 col = mix(vec3(0.75, 0.85, 1.0), vec3(1.0, 0.92, 0.80), tint);
    return col * star * mag * 0.7 * nightFactor;
}

// -------------------------------------------------------------------------
// RenderMoonDisk : composite procedurale d'un disque lunaire avec ombre
// dependant de la phase. Renvoie la couleur ciel modifiee (mix entre baseSky
// et la surface lunaire ponderee par halo + intensity).
//
// Algorithme :
//   1. Si moonIntensity ~= 0 (jour), retourne baseSky inchange.
//   2. Calcule cosA = dot(viewDir, moonDir). Si en dehors du cone de la lune
//      (cosA <= cos(kMoonRadius)), retourne baseSky.
//   3. Construit un repere local (right, up) sur le disque, projete viewDir
//      pour obtenir (u, v) dans le disque.
//   4. Calcule un masque d'ombre via la distance a un cercle decalle
//      d'apres l'illumination (intersection 2 cercles, classique pour
//      simuler les phases).
//   5. Pour les phases tres sombres (0..2 et 13..15), ajoute un peu
//      d'earthshine bleute sur la partie ombragee.
//   6. Mix avec un halo doux (smoothstep) entre baseSky et moonSurface.
// -------------------------------------------------------------------------
vec3 RenderMoonDisk(vec3 viewDir, vec3 baseSky)
{
    if (pc.moonIntensity < 0.001) return baseSky;
    float cosA = dot(viewDir, pc.moonDir);
    const float kMoonRadius = 0.020; // un peu plus gros pour être repérable
    if (cosA <= cos(kMoonRadius * 4.0)) return baseSky; // marge pour le halo nocturne

    vec3 right = normalize(cross(vec3(0.0, 1.0, 0.0), pc.moonDir));
    vec3 up    = cross(pc.moonDir, right);
    float u    = dot(viewDir, right) / sin(kMoonRadius);
    float v    = dot(viewDir, up)    / sin(kMoonRadius);

    // Decalage du cercle d'ombre selon l'illumination. Le signe depend de la
    // phase : avant FullMoon (phase < 7.5) la lune croit a droite, apres elle
    // decroit a gauche.
    float shadowOffset = 1.0 - pc.moonIllumination * 2.0;
    if (pc.moonPhase < 7.5) shadowOffset = -shadowOffset;

    float distFromShadow = length(vec2(u - shadowOffset, v));
    float shadowMask     = smoothstep(1.0, 0.95, distFromShadow);

    vec3 moonSurface = vec3(0.95, 0.92, 0.85) * shadowMask;

    // Wave 4 polish — texture surface lunaire procedurale (no asset needed).
    // V1 simple : value-noise sparse pour simuler des cratere-spots, plus une
    // tache plus large simulant un Mare (ex. Mare Tranquillitatis). La
    // multiplication garde la tonalite generale et assombrit ponctuellement
    // pour donner du relief visuel. Une PR future pourra remplacer par une
    // vraie texture lunaire (cube ou sphere mapping). On applique uniquement
    // si on est dans la zone illuminee (shadowMask > epsilon) pour ne pas
    // crepiter la zone sombre.
    if (shadowMask > 0.01)
    {
        // Value-noise simple a partir des coords (u, v) du disque.
        float craterNoise = fract(sin(dot(vec2(u, v), vec2(12.9898, 78.233))) * 43758.5453);
        // smoothstep(0.85, 0.95) -> ~10% des points donnent un cratere visible.
        craterNoise = smoothstep(0.85, 0.95, craterNoise);
        moonSurface *= 1.0 - craterNoise * 0.25;  // assombrissement 25% ponctuel.

        // Cratere "Mare" plus grand a (u=0.2, v=0.1) — ombre douce ~15%.
        float distFromMare = length(vec2(u - 0.2, v - 0.1));
        float mareMask     = smoothstep(0.4, 0.3, distFromMare);
        moonSurface *= 1.0 - mareMask * 0.15;
    }

    // Earthshine sur les phases tres sombres (0..2 et 13..15) : bleute discret
    // sur la partie ombragee.
    if (pc.moonPhase < 3.0 || pc.moonPhase > 13.0)
    {
        moonSurface += vec3(0.05, 0.06, 0.10) * (1.0 - shadowMask);
    }

    // Disque + halo serré : transition smoothstep entre baseSky et moonSurface.
    float haloFalloff = smoothstep(cos(kMoonRadius * 1.5), cos(kMoonRadius), cosA);
    vec3 withDisk = mix(baseSky, moonSurface * pc.moonIntensity, haloFalloff);

    // Halo nocturne large bleuté autour de la lune -> repérable dans le ciel sombre.
    float glow = smoothstep(cos(kMoonRadius * 4.0), cos(kMoonRadius * 1.2), cosA) * 0.18;
    return withDisk + vec3(0.55, 0.60, 0.75) * glow * pc.moonIntensity;
}

// -------------------------------------------------------------------------
// Lore v1.0.149 — ciel de la LUNE (pc.skyModel ≈ 2) : la Terre bleue vue depuis la
// base de la Lune Noire, à la place du disque lunaire. Disque plus grand (≈ 7°),
// océans bleus, terres vert-brun et nuages blancs procéduraux, terminateur selon la
// phase (même phase que la lune terrestre), fin liseré d'atmosphère bleu ; visible de
// jour comme de nuit (pc.moonIntensity = 1 côté moteur).
// -------------------------------------------------------------------------
float EarthNoise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    float a = StarHash13(vec3(i, 7.0));
    float b = StarHash13(vec3(i + vec2(1.0, 0.0), 7.0));
    float c = StarHash13(vec3(i + vec2(0.0, 1.0), 7.0));
    float d = StarHash13(vec3(i + vec2(1.0, 1.0), 7.0));
    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

vec3 RenderEarthDisk(vec3 viewDir, vec3 baseSky)
{
    float cosA = dot(viewDir, pc.moonDir);
    const float kEarthRadius = 0.062;
    if (cosA <= cos(kEarthRadius * 1.6)) return baseSky;

    vec3 right = normalize(cross(vec3(0.0, 1.0, 0.0), pc.moonDir));
    vec3 up    = cross(pc.moonDir, right);
    float u    = dot(viewDir, right) / sin(kEarthRadius);
    float v    = dot(viewDir, up)    / sin(kEarthRadius);
    float r2   = u * u + v * v;

    // Liseré d'atmosphère (au-delà du disque).
    float rim = smoothstep(1.35, 1.0, sqrt(r2)) * step(1.0, r2);
    if (r2 > 1.0)
        return baseSky + vec3(0.25, 0.45, 0.95) * rim * 0.35;

    // Sphère : normale locale pour un relief et un terminateur arrondis.
    float z = sqrt(max(0.0, 1.0 - r2));
    vec2 sp = vec2(u, v) / max(0.35, z);           // étirement vers le bord
    float land  = smoothstep(0.52, 0.62, EarthNoise(sp * 2.6 + vec2(3.1, 1.7)) * 0.7 + EarthNoise(sp * 6.0) * 0.3);
    float cloud = smoothstep(0.55, 0.75, EarthNoise(sp * 4.2 + vec2(9.3, 2.2)) * 0.6 + EarthNoise(sp * 11.0) * 0.4);
    vec3 ocean  = vec3(0.10, 0.28, 0.62);
    vec3 ground = mix(vec3(0.26, 0.42, 0.20), vec3(0.52, 0.44, 0.30), EarthNoise(sp * 9.0));
    vec3 surf   = mix(ocean, ground, land);
    surf        = mix(surf, vec3(0.92, 0.94, 0.97), cloud * 0.85);

    // Terminateur selon la phase : même décalage que le disque lunaire.
    float shadowOffset = 1.0 - pc.moonIllumination * 2.0;
    if (pc.moonPhase < 7.5) shadowOffset = -shadowOffset;
    float lit = smoothstep(1.0, 0.9, length(vec2(u - shadowOffset, v)));
    lit = max(lit, 0.06);                           // face nocturne à peine visible
    // Limbe légèrement assombri, bord bleuté.
    surf *= mix(0.55, 1.0, z);
    surf += vec3(0.10, 0.18, 0.35) * pow(1.0 - z, 3.0);

    float edge = smoothstep(1.0, 0.97, sqrt(r2));
    return mix(baseSky, surf * lit * 1.4, edge);
}

void main()
{
    // ---- Reconstruct view direction from NDC --------------------------------
    // On échantillonne le PLAN LOINTAIN (z=1.0 en NDC Vulkan) puis on soustrait
    // la position caméra pour obtenir un VRAI rayon de vue monde. Échantillonner
    // le plan proche (z=0.0) sans soustraire la caméra donnait, dès que la caméra
    // n'était pas à l'origine, un viewDir quasi constant sur tout l'écran → ciel
    // uniforme et soleil/lune invisibles (les disques ne se localisaient nulle part).
    vec4 clipPos   = vec4(vUV * 2.0 - 1.0, 1.0, 1.0);
    vec4 worldPos4 = pc.invViewProj * clipPos;
    vec3 worldFar  = worldPos4.xyz / worldPos4.w;
    vec3 viewDir   = normalize(worldFar - pc.cameraPos.xyz);

    // ---- Fond de ciel : analytique OU dégradé legacy ------------------------
    // Chantier ciel 2026-07-17 : pc.skyModel sélectionne la diffusion
    // Rayleigh+Mie (défaut) ou l'ancien dégradé 2 couleurs (repli via
    // config client.sky.analytic=false, zéro rebuild).
    vec3 skyColor;
    const bool lunarSky = pc.skyModel > 1.5; // v1.0.149 : ciel de la Lune (sans atmosphère)
    if (lunarSky)
    {
        // Dégradé bleu nuit (jamais noir pur) : pas de diffusion, horizon à peine plus clair.
        float t = clamp(viewDir.y, 0.0, 1.0);
        skyColor = mix(pc.horizonColor, pc.zenithColor, pow(t, 0.45));
    }
    else if (pc.skyModel > 0.5)
    {
        skyColor = AnalyticSky(viewDir, normalize(pc.lightDir));
    }
    else
    {
        // Dégradé legacy via l'angle vue-zénith. viewDir.y = sinus de
        // l'élévation ; pow(t, 0.6) élargit la bande d'horizon.
        float t = clamp(viewDir.y, 0.0, 1.0);
        float blendFactor = pow(t, 0.6);
        skyColor = mix(pc.horizonColor, pc.zenithColor, blendFactor);
    }

    // ---- Disque solaire NET + couronne + halo atmosphérique -----------------
    // Disque circulaire à bord net (au lieu d'un blob mou), couleur chaude qui
    // vire à l'orange quand le soleil est bas (lever/coucher) -> soleil reconnaissable.
    float sunDot = max(dot(viewDir, pc.lightDir), 0.0);
    float sunAng = acos(clamp(sunDot, -1.0, 1.0)); // angle au centre du soleil (rad)

    const float kSunRadius = 0.045;                       // ~2.5°, nettement visible
    float sunDisk  = smoothstep(kSunRadius, kSunRadius * 0.8, sunAng); // disque net
    float corona   = pow(sunDot, 90.0) * 0.9;             // couronne large
    float haloGlow = pow(sunDot, 7.0)  * 0.40;            // bloom atmosphérique

    // Élévation du soleil (lightDir.y) : bas -> orange, haut -> jaune-blanc chaud.
    float sunElev  = clamp(pc.lightDir.y, 0.0, 1.0);
    vec3  sunCore  = mix(vec3(1.0, 0.45, 0.15), vec3(1.0, 0.92, 0.72), sunElev);
    vec3  haloCol  = mix(vec3(1.0, 0.40, 0.15), pc.horizonColor, sunElev);
    // Disque sur-lumineux (HDR > 1) -> ressort du ciel et alimente le bloom.
    vec3  sunContrib = sunCore * (sunDisk * 2.5 + corona) + haloCol * haloGlow;

    // Pas de soleil quand il est sous l'horizon.
    if (pc.lightDir.y < -0.02)
    {
        sunContrib = vec3(0.0);
    }
    // v1.0.149 — Lune : soleil blanc et net, sans couronne orangée ni halo atmosphérique.
    if (lunarSky)
    {
        sunContrib = vec3(1.0, 0.97, 0.92) * sunDisk * 2.8 + vec3(1.0, 0.96, 0.90) * pow(sunDot, 400.0) * 0.6;
        if (pc.lightDir.y < -0.02) sunContrib = vec3(0.0);
    }

    // ---- Below-horizon transition -------------------------------------------
    // Below the horizon we keep a thin ground-reflection band (darkened horizon colour).
    // Playtest du 17/12/2026 (soir, « la mer s'arrête avant l'horizon, bande grise ») : sous
    // l'horizon, au-delà de la distance d'affichage (1 km), on voit le lointain — la mer au
    // large ou les terres — noyé dans la brume. L'ancienne bande à 30 % de l'horizon faisait un
    // trait gris sombre entre le bout de la mer et le ciel ; désormais horizon voilé et
    // légèrement bleuté (reflet du ciel en incidence rasante), qui s'assombrit vers le bas.
    // Playtest MER-06 (20/12/2026 soir, « à l'horizon, la mer s'arrête net sur une bande
    // gris-blanc ») : ce lointain était à 86-92 % de la couleur de l'horizon, bien plus clair que
    // le bout de la mer affichée (bleu profond + reflet du ciel atténué, ≈ 45-60 % de l'horizon
    // en incidence rasante, water.frag). Il prend désormais cette teinte de mer lointaine, et la
    // transition sous l'horizon est resserrée (plus de dégradé pâle visible) : la mer se poursuit
    // jusqu'à une ligne d'horizon nette sous le ciel clair.
    // Playtest MER-07 (21/12/2026, bande gris clair toujours visible entre la mer et le ciel) :
    // le lointain se règle sur la couleur RÉELLE du ciel à l'horizon (le modèle analytique,
    // pas pc.horizonColor du cycle jour/nuit, plus clair et d'une autre teinte), assombrie et
    // bleuie comme la mer lointaine qui la reflète (≈ 60 %).
    if (viewDir.y < 0.0 && !lunarSky)
    {
        vec3 horizonSky = pc.skyModel > 0.5
            ? AnalyticSky(normalize(vec3(viewDir.x, 0.0, viewDir.z)), normalize(pc.lightDir))
            : pc.horizonColor;
        horizonSky = DuskFloor(horizonSky, normalize(pc.lightDir).y);
        float belowT  = clamp(-viewDir.y / 0.006, 0.0, 1.0);
        vec3 farHaze  = horizonSky * vec3(0.50, 0.60, 0.74) * mix(1.0, 0.72, smoothstep(0.0, 0.25, -viewDir.y));
        // Playtest RND-09 (23/12/2026) : vu de haut, ce qui s'étend au-delà du relief affiché n'est
        // pas la mer mais le même pays noyé dans la brume : même teinte que le relief fondu
        // (lighting.frag : AerialAnalyticHorizon, désaturation 0,45), donc plus de bord visible.
        if (pc.cameraPos.w > 0.0 && pc.skyModel > 0.5)
        {
            vec3  haze    = AerialHorizon(viewDir, normalize(pc.lightDir));
            float hazeLum = dot(haze, vec3(0.2126, 0.7152, 0.0722));
            haze    = mix(haze, hazeLum * vec3(0.92, 0.97, 1.06), 0.45);
            haze    = DuskFloor(haze, normalize(pc.lightDir).y);
            farHaze = mix(farHaze, haze, clamp(pc.cameraPos.w, 0.0, 1.0));
        }
        skyColor = mix(skyColor, farHaze, belowT);
    }
    else if (viewDir.y < 0.0)
    {
        float belowT  = clamp(-viewDir.y / 0.1, 0.0, 1.0);
        skyColor = mix(skyColor, pc.horizonColor * 0.3, belowT);
    }

    // ---- Étoiles nocturnes (lot 3) — sous la lune, fondu au crépuscule ------
    float nightFactor = smoothstep(0.0, -0.12, pc.lightDir.y);
    // v1.0.149 — Lune : étoiles de jour comme de nuit (pas d'atmosphère pour les masquer).
    if (lunarSky) nightFactor = 1.0;
    skyColor += Stars(viewDir, nightFactor);

    // ---- Phase 5 Lunar — disque lunaire procedural ---------------------------
    // Compose le disque lunaire (avec ombre dependant de la phase) sur la
    // couleur ciel courante. Si moonIntensity == 0 (jour), no-op.
    // v1.0.149 — sur la Lune, c'est la Terre bleue qui occupe cette place.
    skyColor = lunarSky ? RenderEarthDisk(viewDir, skyColor) : RenderMoonDisk(viewDir, skyColor);

    // ---- Final colour --------------------------------------------------------
    outColor = vec4(skyColor + sunContrib, 1.0);
}
