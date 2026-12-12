#version 450
// Rendu naturel (12/12/2026) — reflets en espace écran (ScreenSpaceReflectionPass).
// Triangle plein écran sans tampon de sommets ; l'inverse de la vue-projection est
// calculé ici (3 fois par image au lieu d'une fois par pixel) et transmis « flat ».

layout(push_constant) uniform PushConstants {
    mat4 viewProj;   // vue-projection caméra (repère de rendu)
    vec4 cameraPos;  // xyz = caméra ; w = portée maximale des rayons (m)
    vec4 params;     // x = intensité, y = sol mouillé [0,1], z = rugosité limite, w = indice de frame
    vec4 screen;     // xy = 1 / taille écran, zw = taille écran
} pc;

layout(location = 0) out vec2 vUv;
layout(location = 1) flat out mat4 vInvViewProj;

void main()
{
    vUv = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
    gl_Position = vec4(vUv * 2.0 - 1.0, 0.0, 1.0);
    vInvViewProj = inverse(pc.viewProj);
}
