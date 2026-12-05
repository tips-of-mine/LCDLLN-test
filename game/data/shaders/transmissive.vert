#version 450
// Matériaux transmissifs (05/12/2026) : cristaux et autres décors translucides.
// Même format de sommet et d'instance que gbuffer_geometry.vert (binding 0 : sommet 48 o,
// binding 1 : matrice d'instance 64 o) ; dessinés après l'éclairage, dans la passe Water.
layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUv;
layout(location = 3) in vec4 inColor;
layout(location = 4) in vec4 instanceRow0;
layout(location = 5) in vec4 instanceRow1;
layout(location = 6) in vec4 instanceRow2;
layout(location = 7) in vec4 instanceRow3;

layout(push_constant) uniform PushConstants {
    mat4 viewProj;     // 0..63
    vec4 cameraPos;    // xyz = caméra (repère de rendu) ; w = force de la déformation
    vec4 sunDir;       // xyz = direction VERS le soleil ; w = intensité ambiante (luminance)
    vec4 sunColor;     // rgb = radiance du soleil ; w = libre
    vec4 screen;       // xy = 1 / taille écran ; z = indice de matériau (float exact) ; w = libre
} pc;

layout(location = 0) out vec3 vNormal;
layout(location = 1) out vec2 vUv;
layout(location = 2) out vec3 vWorldPos;

void main() {
    mat4 instanceMatrix = mat4(instanceRow0, instanceRow1, instanceRow2, instanceRow3);
    vec4 worldPos = instanceMatrix * vec4(inPosition, 1.0);
    gl_Position = pc.viewProj * worldPos;
    vNormal = mat3(instanceMatrix) * inNormal;
    vUv = inUv;
    vWorldPos = worldPos.xyz;
}
