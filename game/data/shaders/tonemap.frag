#version 450

// Tonemap pass fragment shader (M03.4 + M08.4 LUT + rendu naturel du 12/12/2026).
// Reads SceneColor_HDR, applies exposure, ambiance (étalonnage par biome), courbe
// (AgX par défaut, ACES Narkowicz + gamma 2.2 en repli), vignettage.
// Optional: apply color grading LUT (strip 256x16) with strength blend.
//
// Copie CPU de référence des courbes : src/client/render/ToneCurves.h (tests unitaires,
// calibrage d'exposition) — toute modification des courbes doit y être reportée.

layout(location = 0) in vec2 inUV;

layout(set = 0, binding = 0) uniform sampler2D texSceneColorHDR;
layout(set = 0, binding = 1) uniform sampler2D texLUT;

layout(push_constant) uniform PushConstants
{
    float exposure;
    float strength;  // LUT blend 0..1 (M08.4)
    float curve;     // 0 = ACES Narkowicz + gamma 2.2 (historique) ; 1 = AgX + sRGB exact
    float agxMatch;  // multiplicateur d'exposition AgX (gris moyen aligné sur l'historique)
    vec4  look;      // x = puissance du look AgX, y = saturation du look AgX, z = vignettage [0,1], w = étalonnage actif (0/1)
    vec4  filterSat; // rgb = balance des blancs (linéaire), a = saturation
    vec4  shadowTint;// rgb = teinte des ombres, a = force [0,1]
    vec4  tone;      // x = contraste (log, 1 = neutre), y = rapport largeur/hauteur, zw = réservés
} pc;

layout(location = 0) out vec4 outSceneColorLDR;

// ---------------------------------------------------------------------------
// ACES filmic approximation (Krzysztof Narkowicz, 2015).
// Maps HDR luminances to [0,1] with a filmic shoulder and toe.
// Input and output are linear-light values.
// ---------------------------------------------------------------------------
vec3 ACESFilm(vec3 x)
{
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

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

// ---------------------------------------------------------------------------
// AgX (Troy Sobotka, forme « minimale » de Benjamin Wrensch, 2023).
// Désature progressivement les hautes lumières au lieu d'en décaler la teinte :
// feux, magie et ciels clairs gardent leur couleur. Sortie encodée (≈ gamma 2.2).
// ---------------------------------------------------------------------------
vec3 AgxContrast(vec3 x)
{
    vec3 x2 = x * x;
    vec3 x4 = x2 * x2;
    return 15.5 * x4 * x2 - 40.14 * x4 * x + 31.96 * x4 - 6.868 * x2 * x + 0.4298 * x2 + 0.1191 * x - 0.00232;
}

vec3 AgxEncode(vec3 c)
{
    const mat3 agxIn = mat3(0.842479062253094, 0.0423282422610123, 0.0423756549057051,
                            0.0784335999999992, 0.878468636469772, 0.0784336,
                            0.0792237451477643, 0.0791661274605434, 0.879142973793104);
    const float minEv = -12.47393;
    const float maxEv = 4.026069;
    c = agxIn * c;
    c = clamp(log2(max(c, vec3(1e-10))), minEv, maxEv);
    c = (c - minEv) / (maxEv - minEv);
    return AgxContrast(c);
}

// Look (ASC-CDL simplifié) : puissance puis saturation, dans l'espace encodé.
vec3 AgxLook(vec3 c, float power, float sat)
{
    c = pow(max(c, vec3(0.0)), vec3(power));
    float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
    return l + sat * (c - l);
}

// Retour au linéaire d'affichage (matrice de sortie puis gamma 2.2 de la courbe).
vec3 AgxDecode(vec3 c)
{
    const mat3 agxOut = mat3(1.19687900512017, -0.0528968517574562, -0.0529716355144438,
                             -0.0980208811401368, 1.15190312990417, -0.0980434501171241,
                             -0.0990297440797205, -0.0989611768448433, 1.15107367264116);
    c = agxOut * c;
    return pow(clamp(c, 0.0, 1.0), vec3(2.2));
}

// Encodage sRGB exact (IEC 61966-2-1).
vec3 SrgbEncode(vec3 x)
{
    x = clamp(x, 0.0, 1.0);
    vec3 lo = 12.92 * x;
    vec3 hi = 1.055 * pow(x, vec3(1.0 / 2.4)) - 0.055;
    return mix(hi, lo, vec3(lessThanEqual(x, vec3(0.0031308))));
}

// Étalonnage de l'ambiance (VisualMood), en linéaire scène avant la courbe :
// balance des blancs, contraste log autour du gris moyen, saturation, virage des ombres.
vec3 ApplyMoodGrade(vec3 c)
{
    c *= pc.filterSat.rgb;
    const float kMidGrey = 0.18;
    c = kMidGrey * pow(max(c, vec3(0.0)) / kMidGrey, vec3(pc.tone.x));
    float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c = max(l + pc.filterSat.a * (c - l), vec3(0.0));
    float shadowW = pc.shadowTint.a * (1.0 - smoothstep(0.02, 0.30, l));
    c *= mix(vec3(1.0), pc.shadowTint.rgb, shadowW);
    return c;
}

void main()
{
    // Sample linear-light HDR color.
    vec3 hdr = SanitizeHdr(texture(texSceneColorHDR, inUV).rgb);

    // Apply linear exposure (1.0 = no change; >1.0 brightens; <1.0 darkens).
    vec3 exposed = hdr * pc.exposure;

    // Rendu naturel : ambiance du biome (neutre si désactivée).
    if (pc.look.w > 0.5)
        exposed = ApplyMoodGrade(exposed);

    vec3 gammaCorrected;
    if (pc.curve > 0.5)
    {
        // AgX : exposition alignée sur l'historique (gris moyen identique à l'écran).
        vec3 enc = AgxEncode(exposed * pc.agxMatch);
        enc = AgxLook(enc, pc.look.x, pc.look.y);
        gammaCorrected = SrgbEncode(AgxDecode(enc));
    }
    else
    {
        // Historique : ACES filmic approché puis gamma 2.2.
        vec3 tonemapped = ACESFilm(exposed);
        const float invGamma = 1.0 / 2.2;
        gammaCorrected = pow(tonemapped, vec3(invGamma));
    }

    // Vignettage doux (ambiance), en valeur affichée : 1 au centre, coins assombris.
    if (pc.look.z > 0.001)
    {
        float aspect = max(pc.tone.y, 0.1);
        vec2  d = (inUV - 0.5) * vec2(aspect, 1.0);
        float r = length(d) / length(vec2(aspect, 1.0) * 0.5); // 0 centre, 1 coin
        gammaCorrected *= 1.0 - pc.look.z * smoothstep(0.45, 1.0, r);
    }

    // M08.4: Optional LUT color grading (strip 256x16: 16 slices in v, 16x16 in u per slice).
    vec3 finalColor = gammaCorrected;
    if (pc.strength > 0.001)
    {
        vec3 c = clamp(gammaCorrected, 0.0, 1.0);
        float r_idx = floor(c.r * 15.99);
        float g_idx = floor(c.g * 15.99);
        float b_idx = floor(c.b * 15.99);
        float u = (r_idx * 16.0 + g_idx + 0.5) / 256.0;
        float v = (b_idx + 0.5) / 16.0;
        vec3 lutColor = texture(texLUT, vec2(u, v)).rgb;
        finalColor = mix(gammaCorrected, lutColor, pc.strength);
    }

    outSceneColorLDR = vec4(finalColor, 1.0);
}
