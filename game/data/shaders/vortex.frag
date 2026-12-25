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

// Bruit de la fumée (18/12/2026) : hachage entier du coin de cellule — exact quelle que soit la
// valeur des coordonnées (l'ancien Hash flottant perdait sa précision quand le temps grandissait
// et dessinait des carrés et des lignes).
float SmokeHash(vec2 cell)
{
    uvec2 q = uvec2(ivec2(cell)) * uvec2(1597334677u, 3812015801u);
    uint n = (q.x ^ q.y) * 1597334677u;
    n ^= n >> 16u;
    n *= 2246822519u;
    n ^= n >> 13u;
    return float(n) * (1.0 / 4294967295.0);
}

float SmokeNoise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);   // quintique : pas d'arêtes visibles
    float a = SmokeHash(i);
    float b = SmokeHash(i + vec2(1.0, 0.0));
    float c = SmokeHash(i + vec2(0.0, 1.0));
    float d = SmokeHash(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float SmokeFbm(vec2 p)
{
    // Octaves tournées les unes par rapport aux autres : le réseau ne s'aligne jamais.
    const mat2 rot = mat2(0.80, 0.60, -0.60, 0.80);
    float v = 0.0, amp = 0.5;
    for (int i = 0; i < 4; ++i) { v += amp * SmokeNoise(p); p = rot * p * 2.03 + vec2(17.1, 9.3); amp *= 0.5; }
    return v;
}

// Profondeur de vue (m) d'une profondeur [0, 1] du tampon, déduite de la matrice vue-projection :
// pour une projection perspective, clip.z = A × clip.w + B sur tout l'espace, d'où w = B / (z − A).
float LinearViewDepth(float z)
{
    vec4 r2 = vec4(pc.viewProj[0][2], pc.viewProj[1][2], pc.viewProj[2][2], pc.viewProj[3][2]);
    vec4 r3 = vec4(pc.viewProj[0][3], pc.viewProj[1][3], pc.viewProj[2][3], pc.viewProj[3][3]);
    float A = dot(r2.xyz, r3.xyz) / max(dot(r3.xyz, r3.xyz), 1e-12);
    float B = r2.w - A * r3.w;
    float denom = z - A;
    return abs(denom) > 1e-7 ? B / denom : 1e7;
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

    if (pc.params.z > 3.5)
    {
        // --- Halo de soin (playtest FX-02 du 20/12/2026 soir, revu FX-03 du 21/12/2026 : « un
        // rectangle blanc sur le personnage, très moche ») : l'ancien voile avait un plateau plein
        // sur 55 % de la largeur (bords droits) et une couleur HDR de 1,6 que le tonemapping AgX
        // blanchissait. Désormais : enveloppe gaussienne en largeur et en hauteur (aucun bord), vert
        // saturé de faible intensité (≤ 0,45 avant exposition), filets et étincelles qui montent.
        // v : hauteur relative (0 sol, 1 sommet) ; u : écart à l'axe ; color.w = intensité.
        float v = vLocal.y;
        float u = vLocal.x;
        float time = pc.right.w;
        float across = exp(-u * u * 5.0);                                   // ≈ 0 au bord du plan
        // FX-05 (25/12/2026) : plein dès les semelles (fondu bas de 2 % au lieu de 18 %) et contact
        // au sol resserré (0,12 m au lieu de 0,4 m), sinon mollets et pieds restaient sans halo.
        float along = smoothstep(0.0, 0.02, v) * (1.0 - smoothstep(0.45, 1.0, v));
        float streaks = SmokeFbm(vec2(u * 5.0, v * 1.4 - time * 1.6));
        float sparkle = smoothstep(0.80, 0.96, SmokeFbm(vec2(u * 13.0, v * 8.0 - time * 3.0)));
        float soft = clamp((LinearViewDepth(sceneZ) - LinearViewDepth(gl_FragCoord.z)) / 0.12, 0.0, 1.0);
        float density = across * along * (0.25 + 0.75 * streaks) * soft;
        vec3 green = vec3(0.12, 1.0, 0.28);
        vec3 col = green * (density * 0.45 + sparkle * across * along * 0.9);
        float k = clamp(pc.color.w, 0.0, 1.0);
        // Un peu d'alpha : le vert TEINTE le personnage au lieu de seulement l'éclaircir.
        outColor = vec4(SanitizeHdr(col * k), clamp(density * 0.22 * k, 0.0, 0.25));
        return;
    }

    if (pc.params.z > 2.5)
    {
        // --- Flamme (playtest ORA-40 du 18/12/2026 : bûchers du camp de l'Oracle, la nuit).
        // v : hauteur relative (0 pied, 1 pointe) ; u : écart à l'axe. Langues de feu qui montent
        // vite (bruit défilant vers le haut), cœur clair au pied, pointe orangée qui s'effiloche.
        float v = vLocal.y;
        float u = vLocal.x;
        float time = pc.right.w;
        float halfW = mix(0.85, 0.18, pow(v, 0.8));
        float flick = 0.06 * sin(time * 9.0 + v * 7.0) + 0.04 * sin(time * 13.0 - v * 11.0);
        float du = (u - flick * v) / halfW;
        if (abs(du) > 1.3) discard;
        vec2 q = vec2(u * 2.2, v * 2.6 - time * 2.1);
        float n1 = SmokeFbm(q * 2.0);
        float n2 = SmokeFbm(q * 4.1 + vec2(n1, -time * 1.3));
        float shape = 1.0 - smoothstep(0.45, 1.05, abs(du) + (n2 - 0.5) * 0.7);
        float tip = 1.0 - smoothstep(0.35, 0.95, v + (n1 - 0.5) * 0.6);
        float base = smoothstep(0.0, 0.08, v);
        float soft = clamp((LinearViewDepth(sceneZ) - LinearViewDepth(gl_FragCoord.z)) / 0.6, 0.0, 1.0);
        float density = shape * tip * base * soft;
        vec3 core = vec3(1.0, 0.92, 0.70);
        vec3 col = mix(core, pc.color.rgb, smoothstep(0.05, 0.6, v + (1.0 - shape) * 0.3));
        // Quasi additif (alpha faible) : la flamme éclaire au lieu de masquer.
        outColor = vec4(SanitizeHdr(col * density * pc.color.w), clamp(density * 0.12, 0.0, 0.2));
        return;
    }

    if (pc.params.z > 1.5)
    {
        // --- Colonne de fumée. v : hauteur relative (0 pied, 1 sommet) ; u : écart à l'axe.
        // Playtest du 18/12/2026 : bruit sur réseau entier (plus de carrés ni de lignes quand le
        // temps grandit), volutes isotropes en mètres (plus d'aspect « cascade »), fondus garantis
        // nuls sur les bords du quad (plus de trait horizontal au sommet de chaque couche) et
        // fondu doux contre le décor (plus de coupe nette là où le quad entre dans le puits).
        float v = vLocal.y;
        float u = vLocal.x;
        float time = pc.right.w;
        float radius = pc.center.w;
        float height = pc.params.w;
        // Largeur relative de la colonne : étroite au pied (sortie du puits), large en haut ; le
        // maximum laisse de la marge à l'ondulation pour ne jamais toucher les bords du quad.
        float halfW = mix(0.30, 0.78, pow(v, 0.75));
        // L'axe ondule lentement : la fumée n'est jamais un cylindre droit.
        float sway = 0.08 * sin(v * 5.0 - time * 0.45) + 0.04 * sin(v * 11.0 + time * 0.8);
        float du = (u - sway * v) / halfW;
        if (abs(du) > 1.25) discard;
        // Volutes en mètres : même échelle horizontale et verticale (bouffées de 4 à 5 m) ; le
        // motif monte à ~1,5 m/s et se tord avec la hauteur.
        vec2 metres = vec2(du * halfW * radius, v * height);
        vec2 q = metres * 0.12 + vec2(0.45 * sin(v * 6.0 + time * 0.3), -time * 0.18);
        float n1 = SmokeFbm(q * 2.0);
        float n2 = SmokeFbm(q * 3.7 + vec2(n1 * 1.6, -time * 0.21));
        float wisps = smoothstep(0.22, 0.85, n1 * 0.6 + n2 * 0.55);
        // Profil latéral doux (bords effilochés par le bruit), fondu en bas et en haut.
        float lateral = smoothstep(1.0, 0.1, abs(du) + (n2 - 0.5) * 0.4);
        float fadeIn = smoothstep(0.0, 0.14, v);
        float fadeOut = (1.0 - smoothstep(0.5, 0.95, v + (n1 - 0.5) * 0.25))
                      * (1.0 - smoothstep(0.82, 0.98, v));   // nul au sommet du quad, quoi qu'il arrive
        float edge = 1.0 - smoothstep(1.0, 1.25, abs(du));     // nul avant la découpe latérale
        // Fondu contre le décor : écart de profondeur de vue entre la scène et le fragment (m).
        float soft = clamp((LinearViewDepth(sceneZ) - LinearViewDepth(gl_FragCoord.z)) / 4.0, 0.0, 1.0);
        float density = wisps * lateral * fadeIn * fadeOut * edge * soft;
        float alpha = clamp(density * pc.color.w, 0.0, 0.6);
        // Éclairage : la lueur bleutée du puits éclaire le pied ; le haut est plus sombre et plus gris.
        vec3 lit = pc.color.rgb * mix(0.95, 0.42, v) * (0.8 + 0.4 * n2);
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
