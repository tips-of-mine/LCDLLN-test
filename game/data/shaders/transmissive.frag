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
//   - volume doux (bit 32, fumées et brumes, playtest 17/12/2026) : voir plus bas.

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
