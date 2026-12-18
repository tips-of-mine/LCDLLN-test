#version 450
// Vortex de portail (06/12/2026) : repère d'une entrée de quête ou de raid, et de la sortie
// d'une quête non terminée. Aucun tampon de sommets : un quad de 6 sommets généré ici.
//   mode 0 : disque vertical (plan right/up), centré sur center, de demi-côté 1,25 × rayon
//            (le halo dépasse le disque) ;
//   mode 1 : lueur au sol (plan right/forward), centrée sous le disque, de demi-côté 1,6 × rayon.
//   mode 2 : colonne de fumée (playtest du 17/12/2026, puits de l'Oracle) : quad vertical tourné
//            vers la caméra (right = axe droit de la caméra, horizontal), de demi-largeur
//            center.w (m), qui part de center.xyz (pied de la colonne) et monte de params.w (m).
//            vLocal.x ∈ [-1, 1] (largeur), vLocal.y ∈ [0, 1] (hauteur).
// vLocal : coordonnées du fragment en rayons (1 = bord du disque).

layout(push_constant) uniform PushConstants {
    mat4 viewProj;   // 0..63  : vue-projection (repère de rendu)
    vec4 center;     // xyz = centre du disque ; w = rayon (m)
    vec4 right;      // xyz = axe horizontal du disque (unitaire) ; w = temps (s)
    vec4 color;      // rgb = couleur du type (quête, raid) ; w = éclat [0 terne, 1 vif]
    vec4 params;     // xy = 1 / taille écran ; z = mode (0 disque, 1 sol) ; w = altitude du sol
} pc;

layout(location = 0) out vec2 vLocal;
layout(location = 1) out vec3 vWorldPos;

const vec2 kCorners[6] = vec2[6](
    vec2(-1.0, -1.0), vec2(1.0, -1.0), vec2(1.0, 1.0),
    vec2(-1.0, -1.0), vec2(1.0, 1.0), vec2(-1.0, 1.0));

void main()
{
    vec2 c = kCorners[gl_VertexIndex];
    float radius = pc.center.w;
    vec3 rightAxis = normalize(pc.right.xyz);
    vec3 world;
    if (pc.params.z > 1.5)
    {
        vLocal = vec2(c.x, c.y * 0.5 + 0.5);
        world = pc.center.xyz + rightAxis * (vLocal.x * radius) + vec3(0.0, 1.0, 0.0) * (vLocal.y * pc.params.w);
    }
    else if (pc.params.z < 0.5)
    {
        float ext = 1.25;
        vLocal = c * ext;
        world = pc.center.xyz + rightAxis * (vLocal.x * radius) + vec3(0.0, 1.0, 0.0) * (vLocal.y * radius);
    }
    else
    {
        float ext = 1.6;
        vLocal = c * ext;
        vec3 forward = cross(rightAxis, vec3(0.0, 1.0, 0.0));
        vec3 ground = vec3(pc.center.x, pc.params.w + 0.04, pc.center.z);
        world = ground + rightAxis * (vLocal.x * radius) + forward * (vLocal.y * radius);
    }
    vWorldPos = world;
    gl_Position = pc.viewProj * vec4(world, 1.0);
}
