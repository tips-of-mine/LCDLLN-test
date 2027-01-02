#version 450
// METEO.1 (31/12/2026) — pluie, neige, sable, éclaboussures et particules de combat.
// Aucun tampon de sommets : chaque instance est un quad de 6 sommets généré ici.
//
//   mode 0 pluie | 1 neige | 2 sable | 3 éclaboussures : la position de chaque goutte est une
//     fonction de son numéro et du temps, répétée dans une boîte qui suit la caméra (deux
//     boîtes : proche et détaillée, lointaine et plus grosse). Rien n'est simulé sur le CPU.
//   mode 4 particules de combat : lues dans le tampon uParticles (ParticleSystem).
//   mode 5 air (METEO.4) : plein écran, brume du lac et bourrasques de sable (weather_fx.frag).
//
// Abri : uShelter donne, par case d'un mètre, la hauteur du sol ou du toit ; une goutte sous
// cette hauteur n'est pas dessinée (WeatherShelter.h).
// Vélocité : chaque goutte écrit son propre déplacement (weather_fx.frag, sortie 1) ; sans
// cela, l'anticrénelage temporel mélange dix images et la pluie devient un voile gris.

struct ParticleInstance
{
    vec4 positionSize;
    vec4 color;
    vec4 velocityGlow;
};

layout(std140, set = 0, binding = 1) uniform WeatherFxUbo {
    mat4 viewProj;
    mat4 prevViewProj;
    vec4 cameraPos;     // xyz ; w = durée de l'image (s)
    vec4 cameraRight;   // xyz ; w = 1 / largeur de l'écran
    vec4 cameraUp;      // xyz ; w = 1 / hauteur de l'écran
    vec4 wind;          // xz = décalage cumulé du vent (m) ; yw = vitesse du vent (m/s)
    vec4 fall;          // chute cumulée (m) : x pluie, y neige, z sable ; w = temps (s)
    vec4 light;         // rgb = lumière reçue par une goutte ; w = angle d'un pixel (rad)
    vec4 shelterOrigin; // xy = coin de la grille (x, z) ; z = côté d'une case ; w = cases
    vec4 amounts;       // pluie, neige, sable, éclaboussures [0, 1]
    vec4 lake;          // METEO.4 : centre du lac (x, z), niveau de l'eau (m), brume [0, 1]
    vec4 lakeRadii[8];  // distance de la rive dans 32 directions autour du centre (m)
    vec4 lakeColor;     // rgb de la brume du lac
    vec4 sandDir;       // xy = sens du vent de sable (unitaire), z = chemin parcouru (m), w = sol (m)
    vec4 sandColor;     // rgb de la poussière ; w = part à l'air libre (0 dans une salle close)
} fx;

layout(std430, set = 0, binding = 2) readonly buffer Shelter { float heights[]; } uShelter;
layout(std430, set = 0, binding = 3) readonly buffer Particles { ParticleInstance items[]; } uParticles;

layout(push_constant) uniform PushConstants { uint mode; } pc;

layout(location = 0) out vec2 vLocal;                 // [-1, 1]²
layout(location = 1) out vec4 vColor;                 // rgb, opacité
layout(location = 2) flat out float vGlow;            // 1 = lumière ajoutée, 0 = matière
layout(location = 3) out vec4 vPrevClip;
layout(location = 4) out vec4 vCurrClip;

const vec2 kCorners[6] = vec2[6](
    vec2(-1.0, -1.0), vec2(1.0, -1.0), vec2(1.0, 1.0),
    vec2(-1.0, -1.0), vec2(1.0, 1.0), vec2(-1.0, 1.0));

// Hachage entier (pcg3d) : même résultat sur toutes les cartes, sans motif visible.
vec3 Hash3(uvec3 v)
{
    v = v * 1664525u + 1013904223u;
    v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;
    v ^= v >> 16u;
    v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;
    return vec3(v >> 8u) / 16777216.0;
}

void Discard()
{
    gl_Position = vec4(0.0, 0.0, 2.0, 1.0); // derrière le plan lointain : rien n'est dessiné
    vLocal = vec2(0.0); vColor = vec4(0.0); vGlow = 0.0;
    vPrevClip = vec4(0.0, 0.0, 0.0, 1.0); vCurrClip = vPrevClip;
}

float SurfaceHeight(vec2 xz)
{
    ivec2 c = ivec2(floor((xz - fx.shelterOrigin.xy) / fx.shelterOrigin.z));
    int n = int(fx.shelterOrigin.w);
    if (c.x < 0 || c.y < 0 || c.x >= n || c.y >= n) return -1.0e6;
    return uShelter.heights[c.y * n + c.x];
}

// Quad face caméra : axe long le long de `axis` (demi-longueur comprise), demi-largeur `halfW`.
void EmitStreak(vec3 center, vec3 axis, float halfW, vec3 motion, vec2 corner)
{
    vec3 toCam = fx.cameraPos.xyz - center;
    vec3 side = cross(axis, toCam);
    float sl = length(side);
    side = sl > 1e-5 ? side / sl : fx.cameraRight.xyz;
    vec3 world = center + axis * corner.y + side * (halfW * corner.x);
    vLocal = corner;
    gl_Position = fx.viewProj * vec4(world, 1.0);
    vCurrClip = gl_Position;
    vPrevClip = fx.prevViewProj * vec4(world - motion * fx.cameraPos.w, 1.0);
}

void EmitSprite(vec3 center, float radius, vec3 motion, vec2 corner)
{
    vec3 world = center + (fx.cameraRight.xyz * corner.x + fx.cameraUp.xyz * corner.y) * radius;
    vLocal = corner;
    gl_Position = fx.viewProj * vec4(world, 1.0);
    vCurrClip = gl_Position;
    vPrevClip = fx.prevViewProj * vec4(world - motion * fx.cameraPos.w, 1.0);
}

// Replie p dans la boîte de côtés `box` centrée sur la caméra.
vec3 WrapAroundCamera(vec3 p, vec3 box)
{
    vec3 rel = p - fx.cameraPos.xyz + box * 0.5;
    return fx.cameraPos.xyz - box * 0.5 + mod(rel, box);
}

void main()
{
    uint id = uint(gl_InstanceIndex);
    vec2 corner = kCorners[gl_VertexIndex];
    vGlow = 0.0;

    if (pc.mode == 5u)
    {
        // vPrevClip porte ici un point du plan lointain : le rayon de vue s'interpole exactement.
        vec4 farPoint = inverse(fx.viewProj) * vec4(corner, 1.0, 1.0);
        vLocal = corner; vColor = vec4(0.0); vCurrClip = vec4(0.0, 0.0, 0.0, 1.0);
        vPrevClip = vec4(farPoint.xyz / farPoint.w, 1.0);
        gl_Position = vec4(corner, 0.5, 1.0);
        return;
    }
    if (pc.mode == 4u)
    {
        ParticleInstance p = uParticles.items[id];
        float dist = distance(p.positionSize.xyz, fx.cameraPos.xyz);
        // Jamais plus fin qu'un pixel : l'opacité baisse à la place.
        float minR = dist * fx.light.w * 0.7;
        float radius = max(p.positionSize.w, minR);
        float thin = clamp(p.positionSize.w / max(minR, 1e-5), 0.0, 1.0);
        vGlow = p.velocityGlow.w;
        vColor = vec4(mix(p.color.rgb * fx.light.rgb, p.color.rgb, vGlow), p.color.a * thin * smoothstep(0.2, 0.7, dist));
        vec3 axis = p.velocityGlow.xyz;
        float len = length(axis);
        if (len > radius) EmitStreak(p.positionSize.xyz, axis, radius, vec3(0.0), corner);
        else EmitSprite(p.positionSize.xyz, radius, vec3(0.0), corner);
        return;
    }

    vec3 h = Hash3(uvec3(id, pc.mode * 7919u + 17u, 104729u));
    vec3 h2 = Hash3(uvec3(id, pc.mode * 6151u + 31u, 15485863u));

    if (pc.mode == 3u)
    {
        // Éclaboussure : petit cône d'eau qui s'ouvre au point d'impact, renouvelé en 0,3 s.
        float life = 0.30;
        float clock = fx.fall.w / life + h2.x;
        uint epoch = uint(floor(clock)) & 0xFFFFu;
        float age = fract(clock);
        vec3 r = Hash3(uvec3(id, epoch, 7u));
        vec3 p = WrapAroundCamera(vec3(r.x * 24.0, 0.0, r.y * 24.0), vec3(24.0, 1.0, 24.0));
        p.y = SurfaceHeight(p.xz);
        float dist = distance(p, fx.cameraPos.xyz);
        if (p.y < -1.0e5 || dist > 14.0) { Discard(); return; }
        float radius = mix(0.015, 0.055, age) * mix(0.7, 1.3, r.z);
        p.y += radius * 0.6 + 0.01;
        vColor = vec4(fx.light.rgb * 1.1, 0.42 * (1.0 - age) * (1.0 - smoothstep(9.0, 14.0, dist)) * smoothstep(0.6, 1.4, dist));
        EmitSprite(p, radius, vec3(0.0), corner);
        return;
    }

    // Boîte proche (2 instances sur 3) ou lointaine (1 sur 3).
    bool farBox = (id % 3u) == 2u;
    vec3 box = farBox ? vec3(56.0, 28.0, 56.0) : vec3(22.0, 16.0, 22.0);
    vec3 p = h * box;
    vec3 motion;
    vec3 center;
    if (pc.mode == 0u)
    {
        float speed = mix(0.85, 1.15, h2.x);
        motion = vec3(fx.wind.y, -9.5 * speed, fx.wind.w) * vec3(0.75, 1.0, 0.75);
        p += vec3(fx.wind.x * 0.75, -fx.fall.x * speed, fx.wind.z * 0.75);
    }
    else if (pc.mode == 1u)
    {
        float speed = mix(0.7, 1.3, h2.x);
        float t = fx.fall.w * mix(0.6, 1.4, h2.y) + h2.z * 6.2831853;
        vec3 sway = vec3(sin(t), 0.0, cos(t * 0.83)) * 0.35;
        motion = vec3(fx.wind.y * 0.8, -1.15 * speed, fx.wind.w * 0.8);
        p += vec3(fx.wind.x * 0.8, -fx.fall.y * speed, fx.wind.z * 0.8) + sway;
    }
    else
    {
        float t = fx.fall.w * mix(1.0, 2.2, h2.y) + h2.z * 6.2831853;
        // METEO.4 : chaque grain a son allure et tourbillonne ; ils ne filent plus en traits parallèles.
        float pace = h2.x < 0.5 ? 0.8 : 1.0; // facteurs compatibles avec le repli du vent (22 et 56 m)
        vec3 eddy = vec3(sin(t * 1.7), 0.9 * sin(t * 1.3 + 1.1), cos(t * 1.9));
        motion = vec3(fx.wind.y * pace, -0.25, fx.wind.w * pace) + vec3(cos(t * 1.7) * 1.7, cos(t * 1.3 + 1.1) * 1.17, -sin(t * 1.9) * 1.9) * 0.35;
        p += vec3(fx.wind.x * pace, -fx.fall.z, fx.wind.z * pace) + eddy * 0.35;
    }
    center = WrapAroundCamera(p, box);

    vec3 rel = center - fx.cameraPos.xyz;
    float dist = length(rel);
    if (center.y < SurfaceHeight(center.xz)) { Discard(); return; }
    // Fondu aux bords de la boîte et tout près de l'œil.
    float edge = 1.0 - smoothstep(0.36, 0.5, max(abs(rel.x) / box.x, abs(rel.z) / box.z));
    float fade = edge * smoothstep(0.5, 1.6, dist);
    if (fade <= 0.0) { Discard(); return; }

    float pixel = dist * fx.light.w; // taille d'un pixel à cette distance (m)
    if (pc.mode == 0u)
    {
        float halfW = farBox ? 0.007 : 0.0028;
        float halfL = farBox ? 0.42 : mix(0.14, 0.26, h2.y);
        float w = max(halfW, pixel * 0.55);
        vColor = vec4(fx.light.rgb * 1.15, (farBox ? 0.20 : 0.34) * fade * clamp(halfW / w, 0.12, 1.0));
        EmitStreak(center, normalize(motion) * halfL, w, motion, corner);
    }
    else if (pc.mode == 1u)
    {
        float r = (farBox ? 0.040 : mix(0.011, 0.026, h2.y));
        float w = max(r, pixel * 0.7);
        vColor = vec4(max(fx.light.rgb * 2.3, vec3(dot(fx.light.rgb, vec3(0.2126, 0.7152, 0.0722)) * 2.3)) * vec3(0.96, 0.99, 1.04), 0.92 * fade * clamp((r * r) / (w * w), 0.2, 1.0));
        EmitSprite(center, w, motion, corner);
    }
    else
    {
        // Grains ronds, à peine étirés (« on aurait dit de la pluie », 02/01/2027).
        float r = farBox ? 0.020 : mix(0.004, 0.009, h2.y);
        float w = max(r, pixel * 0.7);
        vColor = vec4(fx.light.rgb * mix(vec3(0.72, 0.50, 0.29), vec3(1.05, 0.80, 0.50), h2.z), 0.55 * fade * clamp((r * r) / (w * w), 0.2, 1.0));
        EmitStreak(center, normalize(motion) * w * 1.6, w, motion, corner);
    }
}
