#version 450
// METEO.1 (31/12/2026) — pluie, neige, sable, éclaboussures et particules de combat.
// Sortie 0 : couleur prémultipliée (mélange ONE, ONE_MINUS_SRC_ALPHA) ; vGlow = 1 : lumière
//   ajoutée (alpha nul), 0 : matière qui recouvre.
// Sortie 1 (cible FxVelocity, effacée à chaque image) : rg = déplacement du fragment (NDC),
//   b = 1. L'anticrénelage temporel (taa.frag) l'utilise à la place de la vélocité du décor.
// Mode 5 (METEO.4) : voile plein écran, mêmes sorties, aucune vélocité propre.
// Occlusion : test de profondeur manuel, adouci sur 20 cm.

layout(location = 0) in vec2 vLocal;
layout(location = 1) in vec4 vColor;
layout(location = 2) flat in float vGlow;
layout(location = 3) in vec4 vPrevClip;
layout(location = 4) in vec4 vCurrClip;

layout(set = 0, binding = 0) uniform sampler2D uSceneDepth;
layout(std140, set = 0, binding = 1) uniform WeatherFxUbo {
    mat4 viewProj;
    mat4 prevViewProj;
    vec4 cameraPos;
    vec4 cameraRight;
    vec4 cameraUp;
    vec4 wind;
    vec4 fall;
    vec4 light;
    vec4 shelterOrigin;
    vec4 amounts;
    vec4 lake;          // METEO.4 : centre du lac (x, z), niveau de l'eau (m), brume [0, 1]
    vec4 lakeRadii[8];  // distance de la rive dans 32 directions autour du centre (m)
    vec4 lakeColor;     // rgb de la brume du lac
    vec4 sandDir;       // xy = sens du vent de sable (unitaire), z = chemin parcouru (m), w = sol (m)
    vec4 sandColor;     // rgb de la poussière ; w = part à l'air libre (0 dans une salle close)
} fx;
layout(std430, set = 0, binding = 2) readonly buffer Shelter { float heights[]; } uShelter;
layout(push_constant) uniform PushConstants { uint mode; } pc;

layout(location = 0) out vec4 outColor;
layout(location = 1) out vec4 outVelocity;

// Profondeur de vue (m) d'une profondeur [0, 1], déduite de la matrice (cf. vortex.frag).
float LinearViewDepth(float z)
{
    vec4 r2 = vec4(fx.viewProj[0][2], fx.viewProj[1][2], fx.viewProj[2][2], fx.viewProj[3][2]);
    vec4 r3 = vec4(fx.viewProj[0][3], fx.viewProj[1][3], fx.viewProj[2][3], fx.viewProj[3][3]);
    float A = dot(r2.xyz, r3.xyz) / max(dot(r3.xyz, r3.xyz), 1e-12);
    float B = r2.w - A * r3.w;
    float denom = z - A;
    return abs(denom) > 1e-7 ? B / denom : 1e7;
}

// ---- METEO.4 — air : brume du lac et bourrasques de sable ------------------
float AirHash(vec2 p)
{
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}
float AirNoise(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(AirHash(i), AirHash(i + vec2(1.0, 0.0)), f.x),
               mix(AirHash(i + vec2(0.0, 1.0)), AirHash(i + vec2(1.0, 1.0)), f.x), f.y);
}
float AirFbm(vec2 p)
{
    return 0.55 * AirNoise(p) + 0.29 * AirNoise(p * 2.13 + 7.7) + 0.16 * AirNoise(p * 4.37 + 19.1);
}

// 1 sur le lac, 0 sur la rive ; la brume déborde à peine de l'eau.
float LakeMask(vec2 rel)
{
    float a = fract(atan(rel.y, rel.x) / 6.2831853) * 32.0;
    int i = int(a) & 31, j = (i + 1) & 31;
    float shore = mix(fx.lakeRadii[i >> 2][i & 3], fx.lakeRadii[j >> 2][j & 3], fract(a));
    float inner = min(14.0, 0.35 * shore);
    return 1.0 - smoothstep(shore - inner, shore + 2.0, length(rel));
}

// Nappe basse et continue, plus épaisse au ras de l'eau, d'où se lèvent des voiles étirés qui
// glissent lentement. Marche limitée à la couche d'air entre l'eau et 5 m de haut.
float LakeMistAlpha(vec3 eye, vec3 dir, float dist, float jitter)
{
    const float kTop = 5.0;
    float y0 = fx.lake.z, y1 = fx.lake.z + kTop;
    float t0 = 0.0, t1 = min(dist, 340.0);
    if (abs(dir.y) > 1e-5)
    {
        float a = (y0 - eye.y) / dir.y, b = (y1 - eye.y) / dir.y;
        t0 = max(t0, min(a, b));
        t1 = min(t1, max(a, b));
    }
    else if (eye.y < y0 || eye.y > y1) return 0.0;
    if (t1 <= t0) return 0.0;
    const int kSteps = 16;
    float tau = 0.0, prev = t0, time = fx.fall.w;
    for (int i = 1; i <= kSteps; ++i)
    {
        float u = float(i) / float(kSteps);
        float t = t0 + (t1 - t0) * u * mix(u, 1.0, 0.35);
        float m = mix(prev, t, jitter);
        vec3 p = eye + dir * m;
        vec2 rel = p.xz - fx.lake.xy;
        float mask = LakeMask(rel);
        if (mask > 0.0)
        {
            float h = max(p.y - y0, 0.0);
            // Le motif se tord lentement : aucun contour fixe ni rond.
            vec2 q = rel * vec2(0.026, 0.041) + vec2(time * 0.009, -time * 0.006);
            vec2 warp = vec2(AirNoise(q * 1.7 + time * 0.013), AirNoise(q * 1.7 + 41.0 - time * 0.011)) - 0.5;
            float veil = AirFbm(q + warp * 1.1);
            float lift = mix(0.6, 2.6, smoothstep(0.35, 0.75, veil)); // hauteur de la nappe (m)
            tau += mask * (0.016 + 0.085 * smoothstep(0.34, 0.72, veil)) * exp(-h / lift)
                * (1.0 - smoothstep(0.7 * kTop, kTop, h)) * smoothstep(3.0, 22.0, m) * (t - prev);
        }
        prev = t;
    }
    return 0.80 * (1.0 - exp(-tau * fx.lake.w * 1.6));
}

// 1 à l'air libre, 0 sous un toit ou une toile (carte des abris, une case par mètre ; même marge que
// SkyExposure dans lighting.frag). Hors de la carte : à l'air libre.
float OpenAir(vec3 p)
{
    ivec2 c = ivec2(floor((p.xz - fx.shelterOrigin.xy) / fx.shelterOrigin.z));
    int n = int(fx.shelterOrigin.w);
    if (c.x < 0 || c.y < 0 || c.x >= n || c.y >= n) return 1.0;
    return smoothstep(-1.9, -1.1, p.y - uShelter.heights[c.y * n + c.x]);
}

// Bourrasques : rideaux de poussière de plusieurs mètres de haut, poussés par le vent, et filets de
// sable qui courent sur le sol. Repère (le long, en travers) du vent.
vec2 SandSpace(vec2 xz)
{
    vec2 d = fx.sandDir.xy;
    return vec2(dot(xz, d) - fx.sandDir.z, dot(xz, vec2(-d.y, d.x)));
}
vec4 SandAir(vec3 eye, vec3 dir, float dist, float flatness, float jitter)
{
    float amount = fx.amounts.z * fx.sandColor.w; // rien dans une salle close, plus grande que la carte des abris
    float reach = min(dist, 110.0);
    const int kSteps = 14;
    float tau = 0.0, thick = 0.0, prev = 1.5;
    for (int i = 1; i <= kSteps && reach > 1.5; ++i)
    {
        float u = float(i) / float(kSteps);
        float t = 1.5 + (reach - 1.5) * u * mix(u, 1.0, 0.3);
        float m = mix(prev, t, jitter);
        vec3 p = eye + dir * m;
        vec2 q = SandSpace(p.xz);
        float h = max(p.y - fx.sandDir.w, 0.0);
        vec2 warp = vec2(AirNoise(q * 0.05 + 3.0), AirNoise(q * 0.05 + 57.0)) - 0.5;
        float curtain = smoothstep(0.42, 0.72, AirFbm(q * vec2(0.022, 0.040) + warp * 0.9 + vec2(0.0, h * 0.03)));
        float d = (0.006 + 0.075 * curtain * exp(-h / 9.0)) * smoothstep(2.0, 11.0, m) * (t - prev) * OpenAir(p);
        tau += d;
        thick += d * curtain;
        prev = t;
    }
    float a = 1.0 - exp(-tau * amount);
    vec3 c = fx.sandColor.rgb * mix(0.80, 1.12, clamp(thick * 1.4, 0.0, 1.0));
    if (flatness > 0.0)
    {
        vec2 q = SandSpace((eye + dir * dist).xz);
        q.y += 1.4 * (AirNoise(q * 0.11) - 0.5);
        float stream = smoothstep(0.50, 0.82, 0.6 * AirNoise(q * vec2(0.20, 1.5)) + 0.4 * AirNoise(q * vec2(0.55, 3.7) + 11.0));
        float s = 0.42 * flatness * amount * OpenAir(eye + dir * dist) * stream * (1.0 - smoothstep(14.0, 48.0, dist)) * smoothstep(1.5, 5.0, dist);
        c = mix(fx.sandColor.rgb * 1.15, c, a / max(a + s * (1.0 - a), 1e-4));
        a = a + s * (1.0 - a);
    }
    return vec4(c, a);
}

void AirPass()
{
    vec3 eye = fx.cameraPos.xyz;
    vec3 dir = normalize(vPrevClip.xyz - eye);
    float sceneZ = texture(uSceneDepth, gl_FragCoord.xy * vec2(fx.cameraRight.w, fx.cameraUp.w)).r;
    vec3 axis = vec3(fx.viewProj[0][3], fx.viewProj[1][3], fx.viewProj[2][3]);
    bool surface = sceneZ < 1.0;
    float dist = surface ? LinearViewDepth(sceneZ) / max(dot(dir, axis), 1e-3) : 1.0e5;
    // Décalage par pixel, renouvelé à chaque image : lissé par l'anticrénelage temporel.
    // Les filets de sable ne courent que sur le sol, ni sur les murs ni dans les feuillages.
    vec3 P = eye + dir * min(dist, 1.0e4);
    vec3 N = cross(dFdx(P), dFdy(P));
    float flatness = surface ? smoothstep(0.70, 0.92, abs(N.y) / max(length(N), 1e-9)) * (1.0 - smoothstep(6.0, 14.0, abs(P.y - fx.sandDir.w))) : 0.0;
    float jitter = fract(52.9829189 * fract(dot(gl_FragCoord.xy + 5.588238 * mod(floor(fx.fall.w * 60.0), 64.0), vec2(0.06711056, 0.00583715))));
    vec4 air = vec4(0.0); // prémultiplié
    if (fx.lake.w > 0.003)
    {
        float a = LakeMistAlpha(eye, dir, dist, jitter);
        air = vec4(fx.lakeColor.rgb * a, a);
    }
    if (fx.amounts.z > 0.003)
    {
        vec4 s = SandAir(eye, dir, dist, flatness, jitter);
        air = vec4(s.rgb * s.a, s.a) + air * (1.0 - s.a);
    }
    if (air.a < 0.002) discard;
    outColor = air;
    outVelocity = vec4(0.0);
}

void main()
{
    if (pc.mode == 5u) { AirPass(); return; }
    float shape;
    if (pc.mode == 0u || pc.mode == 2u)
        shape = (1.0 - vLocal.x * vLocal.x) * (1.0 - vLocal.y * vLocal.y); // trait effilé
    else if (pc.mode == 3u)
    {
        // Couronne : anneau ouvert vers le haut.
        float r = length(vLocal);
        shape = smoothstep(0.45, 0.75, r) * (1.0 - smoothstep(0.8, 1.0, r)) * smoothstep(-0.5, 0.4, vLocal.y);
    }
    else
    {
        float r2 = dot(vLocal, vLocal);
        shape = max(0.0, 1.0 - r2);
        shape *= shape;
    }
    float alpha = clamp(vColor.a * shape, 0.0, 1.0);
    if (alpha < 0.004) discard;

    float sceneZ = texture(uSceneDepth, gl_FragCoord.xy * vec2(fx.cameraRight.w, fx.cameraUp.w)).r;
    if (sceneZ < 1.0)
    {
        // Éclaboussures : posées sur la surface, tolérance de 15 cm (grille d'un mètre).
        float bias = pc.mode == 3u ? 0.15 : 0.0;
        float gap = LinearViewDepth(sceneZ) - LinearViewDepth(gl_FragCoord.z) + bias;
        if (gap <= 0.0) discard;
        alpha *= clamp(gap / 0.2, 0.0, 1.0);
    }
    outColor = vec4(vColor.rgb * alpha, alpha * (1.0 - vGlow));
    vec2 curr = vCurrClip.xy / max(vCurrClip.w, 1e-5);
    vec2 prev = vPrevClip.xy / max(vPrevClip.w, 1e-5);
    // Bord presque transparent : la vélocité du décor derrière reste la bonne (alpha 0 = inchangé).
    outVelocity = alpha > 0.05 ? vec4(curr - prev, 1.0, 1.0) : vec4(0.0);
}
