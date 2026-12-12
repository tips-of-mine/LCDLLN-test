#version 450
// GBuffer geometry fragment shader — M03.3, M07.3 motion vectors
//
// Outputs:
//   location 0 (GBufferA)   : albedo
//   location 1 (GBufferB)   : world-space normal encoded N*0.5+0.5
//   location 2 (GBufferC)   : ORM (R=AO, G=Roughness, B=Metallic)
//   location 3 (GBufferVelocity, R16G16F) : velocity = currNDC - prevNDC (M07.3)

layout(location = 0) in vec3 vNormal;
layout(location = 1) in vec2 vUv;
layout(location = 2) in vec4 vPrevClip;
layout(location = 3) in vec4 vCurrClip;
layout(location = 4) in vec4 vColor;
layout(location = 5) in vec3 vWorldPos; // position MONDE (base TBN cotangente)

struct MaterialGpuData
{
    uint baseColorIndex;
    uint normalIndex;
    uint ormIndex;
    uint flags;
    vec2 tiling;
    vec2 padding;
};

layout(set = 0, binding = 0) uniform sampler2D uTextures[2048]; // = MaterialDescriptorCache::kMaxBindlessTextures
layout(set = 0, binding = 1) readonly buffer MaterialBuffer
{
    MaterialGpuData materials[];
} uMaterialBuffer;

layout(push_constant) uniform PushConstants {
    mat4 prevViewProj;
    mat4 viewProj;
    uint materialIndex;
    float fade;     // 1.0 = opaque (anti-occlusion caméra)
    uint surfaceClass; // rendu naturel (12/12/2026) : 1 = peau (avatars animés), 0 = selon le matériau
    uint _pad2;
} pc;

layout(location = 0) out vec4 outAlbedo;   // GBufferA
layout(location = 1) out vec4 outNormal;  // GBufferB
layout(location = 2) out vec4 outORM;     // GBufferC
layout(location = 3) out vec4 outVelocity; // GBufferVelocity (M07.3, .rg = currNDC - prevNDC)

void main()
{
    // Anti-occlusion caméra : transparence tramée (screen-door). fade=1 -> rien.
    if (pc.fade < 0.999) {
        const float bayer[16] = float[16](
            0.0/16.0,  8.0/16.0,  2.0/16.0, 10.0/16.0,
           12.0/16.0,  4.0/16.0, 14.0/16.0,  6.0/16.0,
            3.0/16.0, 11.0/16.0,  1.0/16.0,  9.0/16.0,
           15.0/16.0,  7.0/16.0, 13.0/16.0,  5.0/16.0);
        ivec2 p = ivec2(gl_FragCoord.xy) & 3;
        if (pc.fade < bayer[p.y * 4 + p.x])
            discard;
    }

    MaterialGpuData mat = uMaterialBuffer.materials[pc.materialIndex];
    vec2 tiledUv = vUv * mat.tiling;

    // ---- BaseColor --------------------------------------------------------
    // Sampled from sRGB texture; GPU hardware linearises on read. Written to
    // sRGB attachment so the hardware re-encodes for storage. The lighting
    // pass will read it as linear (sRGB attachment auto-linearises on sample).
    outAlbedo = texture(uTextures[mat.baseColorIndex], tiledUv);
    // Decoupe alpha (flag AlphaCutout = 4u) : rejette les fragments transparents
    // (feuillages d'arbres : textures de feuilles sur quads transparents).
    if ((mat.flags & 4u) != 0u && outAlbedo.a < 0.5)
        discard;

    // Vertex color albedo (bit 2) : props « nature » (arbres, herbe…) colorés par
    // COLOR_0 sans texture. On remplace l'albedo échantillonné par la couleur de sommet.
    if ((mat.flags & 2u) != 0u)
        outAlbedo = vec4(vColor.rgb, 1.0);

    // Surbrillance d'interaction (chantier C) : si le bit Highlight (1) est posé dans
    // mat.flags, on teinte l'albedo vers un or chaud + on l'éclaircit. Les matériaux
    // normaux (flags=0) ne sont pas affectés.
    if ((mat.flags & 1u) != 0u)
        outAlbedo.rgb = mix(outAlbedo.rgb, vec3(1.0, 0.85, 0.30), 0.45) * 1.25;

    // ---- Normal (base TBN cotangente, sans tangentes pré-calculées) -------
    // Décode la normal-map tangent-space [0,1] → [-1,1], puis la transforme en
    // espace MONDE via une base TBN reconstruite à partir des dérivées écran de
    // la position monde et de l'UV (méthode « cotangent frame », Schüler).
    // Remplace l'ancienne perturbation `N + xy*0.5` qui ignorait l'orientation
    // réelle de la surface (relief plat/incohérent, dépendant de l'orientation).
    vec3 normalSample = texture(uTextures[mat.normalIndex], tiledUv).xyz * 2.0 - 1.0; // [-1,1]
    vec3 N = normalize(vNormal);
    vec3 dp1  = dFdx(vWorldPos);
    vec3 dp2  = dFdy(vWorldPos);
    vec2 duv1 = dFdx(tiledUv);
    vec2 duv2 = dFdy(tiledUv);
    vec3 dp2perp = cross(dp2, N);
    vec3 dp1perp = cross(N, dp1);
    vec3 T = dp2perp * duv1.x + dp1perp * duv2.x;
    vec3 B = dp2perp * duv1.y + dp1perp * duv2.y;
    float maxLen2 = max(dot(T, T), dot(B, B));
    // Garde anti-NaN : UV dégénérée (ex. props vertex-color sans mapping, ou
    // normal-map plate) -> T/B nuls -> on conserve la normale géométrique N.
    if (maxLen2 > 1e-12)
    {
        float invmax = inversesqrt(maxLen2);
        mat3 TBN = mat3(T * invmax, B * invmax, N);
        N = normalize(TBN * normalSample);
    }
    // Rendu naturel (12/12/2026) — classe de surface dans les 2 bits d'alpha de
    // GBufferB (lue par lighting.frag) : 1/3 = peau (avatars animés), 2/3 = feuillage
    // (matériaux à découpe alpha : feuilles, herbes), 1 = standard (inchangé).
    float surfaceA = 1.0;
    if (pc.surfaceClass == 1u)
        surfaceA = 1.0 / 3.0;
    else if ((mat.flags & 4u) != 0u)
        surfaceA = 2.0 / 3.0;
    outNormal = vec4(N * 0.5 + 0.5, surfaceA);

    // ---- ORM --------------------------------------------------------------
    outORM = vec4(texture(uTextures[mat.ormIndex], tiledUv).rgb, 1.0);
    // Lore v1.0.141 — matériau émissif (bit Emissive = 8u, intensité dans padding.x) :
    // GBufferC.a = 1 − émission, comme la lave du terrain (lighting.frag l'ajoute).
    if ((mat.flags & 8u) != 0u)
        outORM.a = 1.0 - clamp(mat.padding.x, 0.0, 1.0);

    // ---- Velocity (M07.3) --------------------------------------------------
    // currNDC - prevNDC for TAA reprojection.
    vec2 prevNDC = vPrevClip.xy / max(vPrevClip.w, 1e-6);
    vec2 currNDC = vCurrClip.xy / max(vCurrClip.w, 1e-6);
    outVelocity = vec4(currNDC - prevNDC, 0.0, 1.0);
}
