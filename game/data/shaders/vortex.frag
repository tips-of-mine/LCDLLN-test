#version 450
// Vortex de portail (06/12/2026) — même objet pour l'entrée d'une quête ou d'un raid et
// pour la sortie d'une quête non terminée ; couleur selon le type (bleu quête, violet raid).
//   mode 0 (disque vertical) : spirale à plusieurs bras qui tourne et s'enroule vers le
//     centre, turbulence, cœur lumineux, anneau de bord vacillant, étincelles en orbite ;
//     la scène derrière est vue à travers, aspirée (déformation en tourbillon).
//   mode 1 (sol) : lueur circulaire et anneau de runes qui tourne lentement.
//   mode 2 (fumée, playtest du 17/12/2026) : colonne de fumée animée qui monte du puits de
//     l'Oracle (bruit fractal qui défile vers le haut et se tord, s'élargit en montant, se défait
//     en haut) ; rgb = couleur × densité (couleur rgb, densité maximale color.w), a = densité.
// Éclat (color.w) : 1 = vif (conditions remplies), 0 = terne (gris bleuté, rotation lente).
// Sortie prémultipliée (mélange ONE, ONE_MINUS_SRC_ALPHA) : rgb = scène déformée × alpha +
// émission, a = couverture du disque (0 pour la lueur au sol : addition pure).
// Occlusion : test de profondeur manuel contre la profondeur de la scène.

layout(location = 0) in vec2 vLocal;
layout(location = 1) in vec3 vWorldPos;

layout(set = 0, binding = 0) uniform sampler2D uSceneColor;  // SceneColor_HDR (éclairée)
layout(set = 0, binding = 1) uniform sampler2D uSceneDepth;  // profondeur de la scène [0, 1]

layout(push_constant) uniform PushConstants {
    mat4 viewProj;
    vec4 center;
    vec4 right;
    vec4 color;
    vec4 params;
} pc;

layout(location = 0) out vec4 outColor;

const float kPi = 3.14159265;
const float kHdrMax = 30000.0;

float Hash(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float ValueNoise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = Hash(i);
    float b = Hash(i + vec2(1.0, 0.0));
    float c = Hash(i + vec2(0.0, 1.0));
    float d = Hash(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float Fbm(vec2 p)
{
    float v = 0.0, amp = 0.5;
    for (int i = 0; i < 4; ++i) { v += amp * ValueNoise(p); p *= 2.03; amp *= 0.5; }
    return v;
}

vec3 SanitizeHdr(vec3 c)
{
    c = mix(c, vec3(0.0), isnan(c));
    return clamp(c, vec3(0.0), vec3(kHdrMax));
}

void main()
{
    vec2 screenUv = gl_FragCoord.xy * pc.params.xy;
    float sceneZ = texture(uSceneDepth, screenUv).r;
    if (gl_FragCoord.z > sceneZ + 1e-5)
        discard;

    float glow = clamp(pc.color.w, 0.0, 1.0);
    // Terne : couleur grisée, plus sombre ; vif : couleur pleine et forte (HDR, nourrit le bloom).
    float luma = dot(pc.color.rgb, vec3(0.2126, 0.7152, 0.0722));
    vec3 tint = mix(mix(vec3(luma) * vec3(0.8, 0.88, 1.0), pc.color.rgb, 0.3), pc.color.rgb, glow);
    float intensity = mix(0.35, 4.0, glow);
    float t = pc.right.w * mix(0.18, 1.0, glow); // rotation lente quand il est terne

    if (pc.params.z > 1.5)
    {
        // --- Colonne de fumée. v : hauteur relative (0 pied, 1 sommet) ; u : écart à l'axe.
        float v = vLocal.y;
        float u = vLocal.x;
        float time = pc.right.w;
        // Largeur relative de la colonne : étroite au pied (sortie du puits), large en haut.
        float halfW = mix(0.32, 0.95, pow(v, 0.75));
        // L'axe ondule lentement : la fumée n'est jamais un cylindre droit.
        float sway = 0.12 * sin(v * 5.0 - time * 0.45) + 0.06 * sin(v * 11.0 + time * 0.8);
        float du = (u - sway * v) / halfW;
        if (abs(du) > 1.3) discard;
        // Volutes : bruit fractal qui monte (défilement vertical) et se tord avec la hauteur.
        vec2 q = vec2(du * 1.6 + 0.35 * sin(v * 6.0 + time * 0.3), v * 3.2 - time * 0.22);
        float n1 = Fbm(q * 2.0);
        float n2 = Fbm(q * 4.3 + vec2(n1 * 1.7, -time * 0.35));
        float wisps = clamp(n1 * 0.65 + n2 * 0.55 - 0.18, 0.0, 1.0);
        // Profil latéral doux (bords effilochés par le bruit), fondu en bas et en haut.
        float lateral = smoothstep(1.0, 0.15, abs(du) + (n2 - 0.5) * 0.45);
        float fadeIn = smoothstep(0.0, 0.12, v);
        float fadeOut = 1.0 - smoothstep(0.55, 1.0, v + (n1 - 0.5) * 0.25);
        float density = wisps * lateral * fadeIn * fadeOut;
        float alpha = clamp(density * pc.color.w, 0.0, 0.9);
        // Éclairage : la lueur bleutée du puits éclaire le pied ; le haut est plus gris et sombre.
        vec3 lit = pc.color.rgb * mix(1.35, 0.55, v) * (0.75 + 0.5 * n2);
        outColor = vec4(SanitizeHdr(lit * alpha), alpha);
        return;
    }

    float r = length(vLocal);
    float a = atan(vLocal.y, vLocal.x);

    if (pc.params.z > 0.5)
    {
        // --- Lueur au sol : halo doux, anneau, runes (tirets) qui tournent.
        if (r > 1.6) discard;
        float halo = exp(-r * r * 1.6) * 0.55;
        float ring = exp(-pow((r - 1.05) / 0.07, 2.0));
        float runeBand = exp(-pow((r - 1.3) / 0.05, 2.0));
        float runes = step(0.45, fract((a + t * 0.25) * 18.0 / (2.0 * kPi)))
                    * step(0.3, Hash(vec2(floor((a + t * 0.25) * 18.0 / (2.0 * kPi)), 7.0)));
        float fade = smoothstep(1.6, 1.35, r);
        vec3 emis = tint * intensity * (halo + ring * 0.9 + runeBand * runes * 1.1) * fade * 0.6;
        outColor = vec4(SanitizeHdr(emis), 0.0);
        return;
    }

    // --- Disque vertical.
    if (r > 1.25) discard;
    float disc = smoothstep(1.0, 0.9, r);                 // intérieur du tourbillon
    // Spirale : l'angle s'enroule vers le centre (logarithme du rayon) et tourne avec le temps.
    float swirlA = a + 2.6 * log(max(r, 0.02)) - t * 1.6;
    float arms = 0.5 + 0.5 * cos(swirlA * 4.0);
    arms = pow(arms, 2.2);
    vec2 polar = vec2(swirlA * 1.4, r * 3.0 - t * 0.9);
    float turb = Fbm(polar * vec2(1.2, 2.0));
    float fine = Fbm(vec2(a * 4.0 + t * 2.5, r * 9.0 - t * 2.0));
    float body = disc * (0.25 + 0.75 * arms) * (0.55 + 0.9 * turb) * (1.0 - 0.35 * r);
    float core = exp(-r * r * 14.0) * (0.8 + 0.4 * sin(t * 3.0));
    // Anneau de bord qui vacille (bruit qui court le long du bord).
    float rimNoise = Fbm(vec2(a * 6.0 + t * 1.2, t * 0.7));
    float rim = exp(-pow((r - 0.97 - 0.03 * rimNoise) / 0.045, 2.0)) * (0.7 + 0.6 * rimNoise);
    float halo = exp(-pow(max(r - 1.0, 0.0) / 0.12, 2.0)) * (1.0 - disc) * 0.35;
    // Étincelles en orbite, aspirées vers le centre.
    float sparks = 0.0;
    for (int i = 0; i < 7; ++i)
    {
        float fi = float(i);
        float life = fract(t * 0.22 + fi * 0.37);
        float sr = mix(1.05, 0.08, life);
        float sa = fi * 2.399 + t * (1.3 + 0.2 * fi) + 3.0 * life;
        vec2 sp = vec2(cos(sa), sin(sa)) * sr;
        float d = length(vLocal - sp);
        sparks += exp(-d * d * 900.0) * (1.0 - life) * 1.6;
    }
    vec3 emis = tint * intensity * (body * 0.85 + core * 1.4 + rim * 1.6 + halo + sparks * glow)
              + vec3(1.0) * intensity * core * 0.35 * glow;

    // Déformation : la scène derrière est tordue dans le sens de la rotation, plus fort au centre.
    float pull = disc * (1.0 - r) * (0.6 + 0.4 * turb);
    vec2 tangent = vec2(-sin(swirlA), cos(swirlA));
    vec2 offset = (tangent * 0.035 + (-vLocal / max(r, 0.05)) * 0.015) * pull * mix(0.4, 1.0, glow);
    vec2 refrUv = clamp(screenUv + offset, vec2(0.001), vec2(0.999));
    // Ne pas lire ce qui est DEVANT le vortex (bavure d'un objet proche) : repli sans décalage.
    if (texture(uSceneDepth, refrUv).r < gl_FragCoord.z)
        refrUv = screenUv;
    vec3 behind = texture(uSceneColor, refrUv).rgb * mix(vec3(1.0), tint, 0.5);

    float alpha = disc * mix(0.55, 0.85, glow);
    vec3 rgb = behind * alpha + emis;
    outColor = vec4(SanitizeHdr(rgb), alpha);
}
