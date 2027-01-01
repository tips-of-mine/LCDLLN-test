#version 450
// METEO.1 (31/12/2026) — pluie, neige, sable, éclaboussures et particules de combat.
// Sortie 0 : couleur prémultipliée (mélange ONE, ONE_MINUS_SRC_ALPHA) ; vGlow = 1 : lumière
//   ajoutée (alpha nul), 0 : matière qui recouvre.
// Sortie 1 (cible FxVelocity, effacée à chaque image) : rg = déplacement du fragment (NDC),
//   b = 1. L'anticrénelage temporel (taa.frag) l'utilise à la place de la vélocité du décor.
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
} fx;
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

void main()
{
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
