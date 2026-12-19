#version 450
// Matériaux transmissifs (05/12/2026) : on voit à travers le décor, déformé et teinté.
// Générique : tout matériau glTF portant KHR_materials_transmission (transmissionFactor)
// passe ici au lieu du GBuffer (cristaux de l'Oracle d'abord ; donjons, grottes ensuite).
//   - réfraction : la scène déjà éclairée (SceneColor_HDR) lue avec un décalage d'UV
//     selon la normale vue depuis la caméra ;
//   - teinte : couleur de base du matériau (texture), éclairage simple soleil + ambiance ;
//   - reflet de Fresnel sur les bords, émission (padding[0]) gardée ;
//   - occlusion : test de profondeur manuel contre la profondeur de la scène ;
//   - faces arrière écartées par la normale (indépendant du sens des triangles) ;
//   - volume doux (bit 32, fumées et brumes, playtest 17/12/2026) : voir plus bas ;
//   - eau calme (bit 64, fontaines, bassins, puits, abreuvoirs, playtest 18/12/2026) : voir
//     plus bas.

layout(location = 0) in vec3 vNormal;
layout(location = 1) in vec2 vUv;
layout(location = 2) in vec3 vWorldPos;

struct MaterialGpuData
{
    uint baseColorIndex;
    uint normalIndex;
    uint ormIndex;
    uint flags;
    vec2 tiling;
    vec2 padding; // [0] = émission (bit 8), [1] = transmission (bit 16)
};

layout(set = 0, binding = 0) uniform sampler2D uTextures[2048];
layout(set = 0, binding = 1) readonly buffer MaterialBuffer
{
    MaterialGpuData materials[];
} uMaterialBuffer;

layout(set = 1, binding = 0) uniform sampler2D uSceneColor;  // SceneColor_HDR (éclairée)
layout(set = 1, binding = 1) uniform sampler2D uSceneDepth;  // profondeur de la scène [0, 1]

layout(push_constant) uniform PushConstants {
    mat4 viewProj;
    vec4 cameraPos;
    vec4 sunDir;
    vec4 sunColor;
    vec4 screen;
} pc;

layout(location = 0) out vec4 outColor;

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

// Eau calme : rides fines qui se déplacent lentement (somme de sinus en mètres), pente (dX, dZ).
vec2 StillWaterSlope(vec2 p, float t)
{
    vec2 s = vec2(0.0);
    const vec3 waves[4] = vec3[4](vec3(0.83, 0.56, 7.0), vec3(-0.45, 0.89, 9.5),
                                  vec3(0.20, -0.98, 12.5), vec3(-0.94, -0.33, 16.0));
    for (int i = 0; i < 4; ++i)
    {
        vec2 d = waves[i].xy;
        float k = waves[i].z;                       // nombre d'onde (rad/m)
        float a = 0.0045 * (1.0 - 0.15 * float(i)); // amplitude (m)
        float ph = dot(d, p) * k + t * (1.1 + 0.35 * float(i));
        s += d * (a * k * cos(ph));
    }
    return s;
}

void main()
{
    vec2 screenUv = gl_FragCoord.xy * pc.screen.xy;
    // Occlusion par la scène opaque (le décor transmissif n'écrit pas la profondeur).
    float sceneZ = texture(uSceneDepth, screenUv).r;
    if (gl_FragCoord.z > sceneZ + 1e-5)
        discard;

    vec3 V = normalize(pc.cameraPos.xyz - vWorldPos);
    vec3 N = normalize(vNormal);
    float NdotV = dot(N, V);
    if (NdotV <= 0.0)
        discard; // face arrière : on ne voit que l'enveloppe la plus proche

    uint matIndex = uint(pc.screen.z + 0.5);
    MaterialGpuData mat = uMaterialBuffer.materials[matIndex];
    vec3 albedo = texture(uTextures[mat.baseColorIndex], vUv * mat.tiling).rgb;
    float transmission = clamp(mat.padding.y, 0.0, 1.0);
    float emission = ((mat.flags & 8u) != 0u) ? clamp(mat.padding.x, 0.0, 1.0) : 0.0;

    // Playtest 17/12/2026 — volume doux (fumées, brumes : bit SoftVolume = 32) : pas de
    // réfraction ; opacité forte au cœur du filet (face à la caméra), nulle sur la
    // silhouette, plafonnée par la transmission ; teinte éclairée par l'ambiance, le soleil
    // et l'émission. Rend une fumée translucide au lieu d'un tube de verre blanc.
    if ((mat.flags & 32u) != 0u)
    {
        vec3 behindSoft = texture(uSceneColor, screenUv).rgb;
        float core = pow(clamp(NdotV, 0.0, 1.0), 2.5);
        float opacity = clamp((1.0 - transmission) * 2.2, 0.0, 0.85) * core;
        vec3 Ls = normalize(pc.sunDir.xyz);
        float diffSoft = 0.5 + 0.5 * dot(N, Ls); // diffusion douce (volume, pas de face sombre)
        vec3 smoke = albedo * (pc.sunColor.rgb * diffSoft * 0.6 + vec3(pc.sunDir.w) + vec3(emission * 3.0));
        vec3 softColor = mix(behindSoft, smoke, opacity);
        softColor = mix(softColor, vec3(0.0), isnan(softColor));
        outColor = vec4(clamp(softColor, vec3(0.0), vec3(30000.0)), 1.0);
        return;
    }

    // Playtest 18/12/2026 — eau calme (bit StillWater = 64) : l'eau des fontaines était un disque
    // gris pâle « gelé » (surface opaque très lisse qui reflétait le ciel laiteux). On voit le fond
    // à travers, assombri et teinté selon l'épaisseur d'eau, avec des rides fines animées, un
    // reflet de Fresnel du ciel (faible de face, fort en rasant) et un éclat de soleil.
    if ((mat.flags & 64u) != 0u)
    {
        float t = pc.sunColor.w;
        vec2 slope = StillWaterSlope(vWorldPos.xz, t);
        vec3 Nw = normalize(vec3(-slope.x, 1.0, -slope.y));
        float NdotVw = clamp(dot(Nw, V), 0.0, 1.0);
        // Réfraction : décalage écran proportionnel à la pente des rides.
        vec2 refrUvW = clamp(screenUv + slope * 0.6 * pc.cameraPos.w * 4.0, vec2(0.001), vec2(0.999));
        float bottomZ = texture(uSceneDepth, refrUvW).r;
        if (bottomZ < gl_FragCoord.z)
        {
            refrUvW = screenUv;
            bottomZ = sceneZ;
        }
        vec3 bottom = texture(uSceneColor, refrUvW).rgb;
        // Épaisseur d'eau traversée (m) : absorption vers la teinte du matériau (eau sombre).
        float thickness = max(LinearViewDepth(bottomZ) - LinearViewDepth(gl_FragCoord.z), 0.0);
        // Playtest du 18/12/2026 (soir) : « aucune eau visible » dans les fontaines d'Altenberg et du
        // Palais — bassins peu profonds, donc eau presque parfaitement claire et invisible. La
        // clarté est plafonnée à 60 % : l'eau garde toujours une teinte propre.
        // Playtest du 19/12/2026 : toujours « vasque vide et sombre » à Altenberg — l'eau prenait la
        // couleur assombrie du fond. Clarté plafonnée à 35 % et teinte d'eau plus claire et plus
        // bleue, éclairée comme une surface (la vasque se lit remplie, même à l'ombre).
        float clarity = exp(-thickness * 1.6) * 0.35;
        // Teinte d'eau verte-bleue (l'albédo du matériau peut être gris) mêlée à l'albédo.
        vec3 deep = mix(albedo, vec3(0.18, 0.38, 0.46), 0.7) * (pc.sunDir.w * 0.85 + pc.sunColor.rgb * 0.10);
        vec3 through = mix(deep, bottom * mix(vec3(1.0), albedo * 1.6, 0.5), clarity);
        // Reflet du ciel : teinte de l'ambiance (pas de cubemap ici), Fresnel de Schlick (F0 = 0,02).
        float fres = 0.22 + 0.78 * pow(1.0 - NdotVw, 5.0); // reflet visible même de face (19/12 : 0,10 → 0,22)
        vec3 skyTint = vec3(0.55, 0.64, 0.74) * (pc.sunDir.w * 1.1 + dot(pc.sunColor.rgb, vec3(0.33)) * 0.12);
        vec3 Lw = normalize(pc.sunDir.xyz);
        vec3 Hw = normalize(Lw + V);
        float glint = pow(max(dot(Nw, Hw), 0.0), 220.0) * 2.4;
        vec3 water = mix(through, skyTint, fres) + pc.sunColor.rgb * glint;
        water = mix(water, vec3(0.0), isnan(water));
        outColor = vec4(clamp(water, vec3(0.0), vec3(30000.0)), 1.0);
        return;
    }

    // Réfraction : décalage écran selon la normale projetée (plus fort de face).
    vec3 Nv = N - V * NdotV; // composante de la normale perpendiculaire à la vue
    vec4 clipN = pc.viewProj * vec4(vWorldPos + Nv, 1.0);
    vec4 clipP = pc.viewProj * vec4(vWorldPos, 1.0);
    vec2 dir = clipN.xy / max(clipN.w, 1e-4) - clipP.xy / max(clipP.w, 1e-4);
    float len = length(dir);
    dir = len > 1e-5 ? dir / len : vec2(0.0);
    vec2 refrUv = screenUv - dir * pc.cameraPos.w * (0.5 + 0.5 * NdotV);
    refrUv = clamp(refrUv, vec2(0.001), vec2(0.999));
    // Ne pas lire ce qui est DEVANT le cristal (bavure d'un objet proche) : repli sans décalage.
    if (texture(uSceneDepth, refrUv).r < gl_FragCoord.z)
        refrUv = screenUv;
    vec3 behind = texture(uSceneColor, refrUv).rgb;

    // Surface : éclairage simple (le décor transmissif ne passe pas par lighting.frag).
    vec3 L = normalize(pc.sunDir.xyz);
    float diff = max(dot(N, L), 0.0);
    vec3 lit = albedo * (pc.sunColor.rgb * diff + vec3(pc.sunDir.w));
    vec3 H = normalize(L + V);
    float spec = pow(max(dot(N, H), 0.0), 64.0) * 0.25;

    float fresnel = pow(1.0 - clamp(NdotV, 0.0, 1.0), 4.0);
    // À travers : la scène filtrée par la teinte du cristal ; bords : surface et reflet.
    vec3 through = behind * mix(vec3(1.0), albedo, 0.65);
    vec3 surface = lit + pc.sunColor.rgb * spec;
    float seeThrough = transmission * (1.0 - fresnel * 0.75);
    vec3 color = mix(surface, through, seeThrough) + albedo * emission * 6.0 * 0.5;

    // Même garde HDR que lighting.frag (pas de NaN ni d'infini vers le bloom).
    color = mix(color, vec3(0.0), isnan(color));
    outColor = vec4(clamp(color, vec3(0.0), vec3(30000.0)), 1.0);
}
