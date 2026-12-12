#version 450
// Rendu naturel (12/12/2026) — reflets en espace écran (SSR) et sols mouillés.
//
// Dessiné dans la passe « Water », juste après la copie de la scène éclairée vers
// SceneColor_HDR_PostWater et AVANT l'eau (l'eau garde son propre SSR). Mélange
// ADDITIF signé : la sortie est la CORRECTION à apporter à la scène éclairée.
//
// L'éclairage (lighting.frag) a déjà ajouté un reflet « ciel » (IBL préfiltré). Ici,
// pour les surfaces lisses (métal, dalles polies, cristaux, flaques) et les sols
// mouillés par la pluie, on remplace ce reflet de ciel par le reflet réel de la
// scène quand le rayon réfléchi la touche à l'écran :
//     correction = [mix(cielMouillé, scène, confiance) × poidsMouillé] − cielSec × poidsSec
// Sans rayon touché et sol sec, la correction est nulle (rendu inchangé).
// Pluie : les surfaces tournées vers le ciel deviennent lisses (flaques) et leur
// diffus s'assombrit un peu (un sol mouillé est plus sombre).
//
// Entrées (set 0) : 0 SceneColor_HDR, 1 profondeur, 2 GBufferA (albédo sRGB->linéaire),
// 3 GBufferB (normale), 4 GBufferC (ORM), 5 cubemap préfiltrée (IBL), 6 LUT BRDF.

layout(location = 0) in vec2 vUv;
layout(location = 1) flat in mat4 vInvViewProj;

layout(set = 0, binding = 0) uniform sampler2D   uSceneColor;
layout(set = 0, binding = 1) uniform sampler2D   uDepth;
layout(set = 0, binding = 2) uniform sampler2D   uGbufA;
layout(set = 0, binding = 3) uniform sampler2D   uGbufB;
layout(set = 0, binding = 4) uniform sampler2D   uGbufC;
layout(set = 0, binding = 5) uniform samplerCube uPrefilter;
layout(set = 0, binding = 6) uniform sampler2D   uBrdfLut;

layout(push_constant) uniform PushConstants {
    mat4 viewProj;   // vue-projection caméra (repère de rendu)
    vec4 cameraPos;  // xyz = caméra ; w = portée maximale des rayons (m)
    vec4 params;     // x = intensité, y = sol mouillé [0,1], z = rugosité limite, w = indice de frame
    vec4 screen;     // xy = 1 / taille écran, zw = taille écran
} pc;

layout(location = 0) out vec4 outColor;

const float kMinRgh = 0.04; // même plancher que lighting.frag
const float kDielF0 = 0.04;

// Position monde d'un point écran (uv, profondeur Vulkan [0,1]).
vec3 WorldFromDepth(vec2 uv, float depth)
{
    vec4 p = vInvViewProj * vec4(uv * 2.0 - 1.0, depth, 1.0);
    return p.xyz / p.w;
}

// Bruit de gradient entrelacé (variation du départ des rayons, lissée par le TAA).
float Ign(vec2 pixel)
{
    pixel += 5.588238 * mod(pc.params.w, 64.0);
    return fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715))));
}

// Bruit de valeur 2D (motif des flaques, stable en espace monde).
float Hash12(vec2 p)
{
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}
float ValueNoise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = Hash12(i);
    float b = Hash12(i + vec2(1.0, 0.0));
    float c = Hash12(i + vec2(0.0, 1.0));
    float d = Hash12(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

// Poids spéculaire d'environnement (split-sum : F_roughness × échelle + biais).
vec3 EnvSpecWeight(vec3 F0, float NdotV, float roughness)
{
    vec3 Fr = F0 + (max(vec3(1.0 - roughness), F0) - F0) * pow(1.0 - NdotV, 5.0);
    vec2 brdf = texture(uBrdfLut, vec2(NdotV, roughness)).rg;
    return Fr * brdf.x + brdf.y;
}

// Reflet de ciel (IBL préfiltré) le long de R pour une rugosité donnée.
vec3 EnvRadiance(vec3 R, float roughness)
{
    float lod = roughness * float(textureQueryLevels(uPrefilter) - 1);
    return textureLod(uPrefilter, R, lod).rgb;
}

// Marche le long du rayon réfléchi (pas croissants, distances monde) et cherche la
// surface traversée. Renvoie la couleur touchée (rgb) et une confiance (a, 0..1) qui
// s'éteint aux bords de l'écran, au bout de la portée et pour les surfaces rugueuses.
vec4 Trace(vec3 P, vec3 R, float camDistP)
{
    const int kSteps = 36;
    float maxDist = max(pc.cameraPos.w, 1.0);
    // Premier pas proportionnel à la distance (précision du tampon de profondeur).
    float stepLen = clamp(0.03 * camDistP, 0.08, 1.5);
    float t = stepLen * (0.5 + Ign(gl_FragCoord.xy));
    float prevT = 0.0;
    for (int i = 0; i < kSteps; ++i)
    {
        if (t > maxDist) break;
        vec3 Q = P + R * t;
        vec4 clip = pc.viewProj * vec4(Q, 1.0);
        if (clip.w <= 1e-4) break;
        vec3 ndc = clip.xyz / clip.w;
        vec2 uv = ndc.xy * 0.5 + 0.5;
        if (uv.x <= 0.0 || uv.x >= 1.0 || uv.y <= 0.0 || uv.y >= 1.0 || ndc.z >= 1.0) break;
        float sceneDepth = texture(uDepth, uv).r;
        if (sceneDepth < ndc.z)
        {
            float dq = length(Q - pc.cameraPos.xyz);
            float ds = length(WorldFromDepth(uv, sceneDepth) - pc.cameraPos.xyz);
            float thickness = max(0.5, stepLen * 2.0);
            if (dq - ds < thickness)
            {
                // Affinage par dichotomie entre le pas précédent et l'actuel.
                float lo = prevT, hi = t;
                for (int k = 0; k < 5; ++k)
                {
                    float mid = 0.5 * (lo + hi);
                    vec4 c = pc.viewProj * vec4(P + R * mid, 1.0);
                    vec3 n = c.xyz / c.w;
                    if (texture(uDepth, n.xy * 0.5 + 0.5).r < n.z) hi = mid; else lo = mid;
                }
                vec4 c = pc.viewProj * vec4(P + R * hi, 1.0);
                vec2 hitUv = (c.xy / c.w) * 0.5 + 0.5;
                if (texture(uDepth, hitUv).r >= 0.9999) break; // le ciel n'est pas un toucher
                vec2  edge  = smoothstep(vec2(0.0), vec2(0.1), hitUv) * smoothstep(vec2(0.0), vec2(0.1), 1.0 - hitUv);
                float reach = 1.0 - smoothstep(0.6 * maxDist, maxDist, hi);
                return vec4(textureLod(uSceneColor, hitUv, 0.0).rgb, edge.x * edge.y * reach);
            }
        }
        prevT = t;
        t += stepLen;
        stepLen *= 1.15;
    }
    return vec4(0.0);
}

void main()
{
    outColor = vec4(0.0);
    float depth = texture(uDepth, vUv).r;
    if (depth >= 1.0)
        return; // ciel

    vec3  P  = WorldFromDepth(vUv, depth);
    vec3  N  = normalize(texture(uGbufB, vUv).rgb * 2.0 - 1.0);
    vec4  orm = texture(uGbufC, vUv);
    float roughDry = max(orm.g, kMinRgh);
    float metallic = orm.b;
    vec3  albedo = texture(uGbufA, vUv).rgb;
    vec3  V = normalize(pc.cameraPos.xyz - P);
    float NdotV = max(dot(N, V), 1e-4);
    float camDist = length(pc.cameraPos.xyz - P);

    // Pluie : surfaces tournées vers le ciel mouillées, sauf métal. Les flaques (motif
    // monde de quelques mètres) deviennent des miroirs ; ailleurs le sol est juste humide.
    float wet = pc.params.y * smoothstep(0.55, 0.9, N.y) * (1.0 - metallic);
    float puddle = smoothstep(0.45, 0.70, ValueNoise(P.xz * 0.35) * 0.7 + ValueNoise(P.xz * 1.3) * 0.3);
    float roughWet = mix(roughDry, 0.06, wet * mix(0.35, 0.95, puddle));

    float cutoff = max(pc.params.z, 0.05);
    float smoothness = 1.0 - smoothstep(cutoff * 0.6, cutoff, roughWet);
    if (smoothness <= 0.0 && wet <= 0.0)
        return; // surface rugueuse et sèche : rendu inchangé

    vec3 F0 = mix(vec3(kDielF0), albedo, metallic);
    vec3 R  = reflect(-V, N);

    vec4 hit = vec4(0.0);
    if (smoothness > 0.0 && dot(R, N) > 0.0)
        hit = Trace(P, R, camDist);
    hit.a *= smoothness;

    float ao = orm.r;
    vec3 envDry = EnvRadiance(R, roughDry) * EnvSpecWeight(F0, NdotV, roughDry);
    vec3 envWet = EnvRadiance(R, roughWet);
    vec3 refl   = mix(envWet, hit.rgb, hit.a) * EnvSpecWeight(F0, NdotV, roughWet);
    vec3 correction = (refl - envDry) * ao * pc.params.x;

    // Sol mouillé plus sombre (diffus absorbé par le film d'eau).
    vec3 scene = texture(uSceneColor, vUv).rgb;
    correction -= scene * (0.3 * wet);

    // Jamais en dessous du noir, jamais d'explosion (reflet d'un pixel très lumineux).
    correction = clamp(correction, -scene, vec3(64.0));
    if (any(isnan(correction)))
        correction = vec3(0.0);
    outColor = vec4(correction, 0.0);
}
