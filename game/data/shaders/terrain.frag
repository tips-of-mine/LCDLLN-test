#version 450
// M34.2/M34.3: Terrain fragment shader — texture splatting with triplanar projection
//              + hole mask discard (M34.3).
//
// Reads per-layer weights from the splat map (R=grass, G=dirt, B=rock, A=snow),
// samples albedo/normal/ORM from 2D texture arrays using triplanar projection
// (avoids UV stretching on steep slopes), and blends by normalised splat weights.
//
// M34.3 addition: samples hole mask (R8_UNORM, binding 7). Fragments where the
// mask value < 0.5 are discarded (holes / cave entrances).
// Ticket 010: grass / surface-detail mask (R8_UNORM, binding 8), UV = splat UV.
// v1.0.123: Enfers — quand ubo.terrainOrigin.z > 0.5, le canal A (neige) est la LAVE :
//   couleur procédurale (croûte sombre + lave en fusion qui coule lentement, temps =
//   ubo.terrainOrigin.w) et émission écrite dans GBufferC.a = 1 − émission (1 = rien,
//   valeur de toutes les autres géométries) ; lighting.frag l'ajoute après l'éclairage
//   (la lave n'est pas assombrie la nuit).
// v1.0.141: rocher de l'Oracle — quand ubo.terrainOrigin.z > 1.5, le canal A est rendu en
//   CRISTAL bleu (crystalColor, facettes procédurales) là où la roche (canal B) est aussi
//   présente ; la neige pure et la pierre blanche des escaliers restent inchangées.
// Playtest ORA-04 (12/12/2026) : facettes fines (≈ 4,5 m) dans la couleur et la normale du
//   cristal, bleu un peu plus clair, très faible lueur propre la nuit (GBufferC.a).
//
// Outputs into 4 GBuffer attachments compatible with GeometryPass layout:
//   location 0 (GBufferA)        : albedo RGBA8
//   location 1 (GBufferB)        : world normal encoded N*0.5+0.5
//   location 2 (GBufferC)        : ORM (R=AO, G=Roughness, B=Metallic)
//   location 3 (GBufferVelocity) : R16G16_SFLOAT velocity = currNDC - prevNDC

layout(location = 0) in vec2 vUV;
layout(location = 1) in vec3 vWorldPos;
layout(location = 2) in vec4 vPrevClip;
layout(location = 3) in vec4 vCurrClip;

// ── Descriptor bindings ───────────────────────────────────────────────────────
layout(set = 0, binding = 1) uniform sampler2D   uNormalMap;    // terrain macro normal (Sobel)
layout(set = 0, binding = 2) uniform TerrainFrameUbo {
    mat4  viewProj;
    mat4  prevViewProj;
    vec4  cameraPos;
    vec4  terrainParams;
    vec4  terrainOrigin; // x=originX, y=originZ, z=1 si canal A = lave (v1.0.123), w=temps (s)
    vec4  layerTiling; // x=grass, y=dirt, z=rock, w=snow (metres per tile)
    vec4  texOffsetX;  // décalage X du pavage par couche (m) : pavage en coordonnées globales
    vec4  texOffsetZ;  // décalage Z du pavage par couche (m)
    vec4  coastParams; // EAU.6 : x=niveau de la mer (m), y=1 si cellule maritime, z=montée max des vagues (m), w=0
} ubo;
layout(set = 0, binding = 3) uniform sampler2D      uSplatMap;    // RGBA8: R=grass,G=dirt,B=rock,A=snow
layout(set = 0, binding = 4) uniform sampler2DArray uAlbedoArray; // 4 layers RGBA8
layout(set = 0, binding = 5) uniform sampler2DArray uNormalArray; // 4 layers RGBA8 tangent-space
layout(set = 0, binding = 6) uniform sampler2DArray uORMArray;    // 4 layers RGBA8 (R=AO,G=rough,B=metal)
// M34.3: hole mask (R8_UNORM). 0.0 = hole (fragment discarded), 1.0 = solid.
layout(set = 0, binding = 7) uniform sampler2D      uHoleMask;
// 010: detail mask (herbe). 0 = pas d’effet. ubo.terrainParams.w = intensité globale (0 = désactivé).
layout(set = 0, binding = 8) uniform sampler2D      uGrassMask;

// ── Push constants ────────────────────────────────────────────────────────────
layout(push_constant) uniform PC {
    float patchOriginX;
    float patchOriginZ;
    float morphFactor;
    int   lodLevel;
    int   noUserTextures; // 0 = rendu normal, 1 = orange uni (World Editor sans texture utilisateur)
    float edgeLodWest;    // RND-08 : lus par terrain.vert
    float edgeLodEast;
    float edgeLodSouth;
    float edgeLodNorth;
} pc;

// ── GBuffer outputs ───────────────────────────────────────────────────────────
layout(location = 0) out vec4 outAlbedo;    // GBufferA
layout(location = 1) out vec4 outNormal;    // GBufferB
layout(location = 2) out vec4 outORM;       // GBufferC
layout(location = 3) out vec4 outVelocity;  // GBufferVelocity

// ─────────────────────────────────────────────────────────────────────────────
// Triplanar sampling helper
//
// Samples a texture array at the given layer index from three world-space planes
// (YZ, XZ, XY) and blends the results by the absolute value of the surface normal.
// The blend sharpness is controlled by the power applied to the blend weights.
// The UV coordinates are scaled by (1.0 / tilingMetres) so that one tile spans
// `tilingMetres` world units.
// ─────────────────────────────────────────────────────────────────────────────
vec4 triplanarSample(sampler2DArray arr, float layer,
                     vec3 worldPos, vec3 normal, float tilingMetres)
{
    float invTiling = 1.0 / max(tilingMetres, 0.1);

    // UVs for each projection plane
    vec2 uvYZ = worldPos.yz * invTiling; // sampled along X axis
    vec2 uvXZ = worldPos.xz * invTiling; // sampled along Y axis (top-down)
    vec2 uvXY = worldPos.xy * invTiling; // sampled along Z axis

    // Blend weights: absolute normal components, bias for sharper transitions
    vec3 blend = abs(normal);
    blend = max(blend - 0.2, 0.0);
    float blendSum = blend.x + blend.y + blend.z;
    blend /= max(blendSum, 1e-6);

    vec4 xSample = texture(arr, vec3(uvYZ, layer));
    vec4 ySample = texture(arr, vec3(uvXZ, layer));
    vec4 zSample = texture(arr, vec3(uvXY, layer));

    return xSample * blend.x + ySample * blend.y + zSample * blend.z;
}

// MET-02 (02/01/2027) — normale de détail triplanaire, rendue dans le repère du MONDE (encodée
// 0,5 + 0,5). Chaque projection a son propre repère tangent : z de la texture = axe de projection,
// orienté comme la surface. Avant, la normale tangente (0, 0, 1) était ajoutée telle quelle au
// relief : un sol plat était éclairé comme penché à 45° vers +Z, et aucune flaque ne s'y formait.
vec3 triplanarNormal(float layer, vec3 worldPos, vec3 normal, float tilingMetres)
{
    float invTiling = 1.0 / max(tilingMetres, 0.1);
    vec3 blend = max(abs(normal) - 0.2, 0.0);
    blend /= max(blend.x + blend.y + blend.z, 1e-6);
    vec3 s = vec3(normal.x < 0.0 ? -1.0 : 1.0, normal.y < 0.0 ? -1.0 : 1.0, normal.z < 0.0 ? -1.0 : 1.0);
    vec3 tx = texture(uNormalArray, vec3(worldPos.yz * invTiling, layer)).rgb * 2.0 - 1.0;
    vec3 ty = texture(uNormalArray, vec3(worldPos.xz * invTiling, layer)).rgb * 2.0 - 1.0;
    vec3 tz = texture(uNormalArray, vec3(worldPos.xy * invTiling, layer)).rgb * 2.0 - 1.0;
    vec3 n = vec3(tx.z * s.x, tx.x, tx.y) * blend.x
           + vec3(ty.x, ty.z * s.y, ty.y) * blend.y
           + vec3(tz.x, tz.y, tz.z * s.z) * blend.z;
    return n * 0.5 + 0.5;
}

// ─────────────────────────────────────────────────────────────────────────────
// v1.0.123 — lave procédurale (Enfers)
// ─────────────────────────────────────────────────────────────────────────────
float lavaHash(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float lavaNoise(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(lavaHash(i), lavaHash(i + vec2(1.0, 0.0)), u.x),
               mix(lavaHash(i + vec2(0.0, 1.0)), lavaHash(i + vec2(1.0, 1.0)), u.x), u.y);
}

float lavaFbm(vec2 p)
{
    float s = 0.0, a = 0.5;
    for (int k = 0; k < 4; ++k) { s += a * lavaNoise(p); p = p * 2.03 + vec2(17.1, 9.7); a *= 0.5; }
    return s;
}

// v1.0.141 — cristal du rocher de l'Oracle (T2-P044, T3-P005) : grandes facettes de
// tons bleu-gris, ardoise et violet (cellules de bruit en 3D, pas de monochrome).
// v1.0.145 (BD-T2 p.44 case 1 : un bloc nettement BLEU) : bleu plus franc et plus clair
// (le gris-bleu sombre virait au gris sous la perspective aérienne), cellules déformées par
// un bruit (plus de quadrillage régulier visible de loin) et arêtes en FISSURES sombres au
// lieu de lignes claires. Couleur linéaire, ~ texture T_Decor_Crystal_Blue.
vec3 crystalColor(vec3 p)
{
    vec2 warp = vec2(lavaNoise(p.xz * 0.013 + p.y * 0.007), lavaNoise(p.zx * 0.011 - p.y * 0.009));
    vec3 q = p * 0.045 + vec3(warp.x, 0.6 * (warp.x - warp.y), warp.y) * 1.4;
    vec3 c = floor(q);
    float f = lavaHash(c.xz + c.y * 17.31);
    float g = lavaHash(c.zy + c.x * 7.13);
    vec3 base = mix(vec3(0.055, 0.12, 0.36), vec3(0.09, 0.19, 0.46), f);
    base = mix(base, vec3(0.10, 0.11, 0.33), step(0.82, g));      // facettes violacées
    base = mix(base, vec3(0.06, 0.17, 0.30), step(0.88, f) * 0.7); // facettes sarcelle
    vec3 e = abs(fract(q) - 0.5);
    float crack = smoothstep(0.44, 0.495, max(e.x, max(e.y, e.z)));
    float n = lavaNoise(p.xz * 0.25 + p.y * 0.11);
    // Playtest ORA-04 (12/12/2026, « grandes surfaces lisses presque sans détail ») : seconde
    // échelle de facettes (≈ 4,5 m) qui module le ton des grandes cellules (≈ 22 m) et y
    // trace de fines fissures ; bleu un peu plus clair (aplats gris sous la perspective).
    vec3 qf = p * 0.22 + vec3(warp.y, warp.x, warp.y) * 0.8;
    vec3 cf = floor(qf);
    float ff = lavaHash(cf.xz + cf.y * 13.7);
    vec3 ef = abs(fract(qf) - 0.5);
    float crackF = smoothstep(0.46, 0.497, max(ef.x, max(ef.y, ef.z)));
    vec3 col = base * 1.18 * (0.78 + 0.3 * n) * (0.86 + 0.28 * ff);
    col = mix(col, col * 0.62, crackF * 0.55);
    return mix(col, base * 0.45, crack * 0.75);
}

// Playtest ORA-04 — normale de facette du cristal : chaque petite cellule (≈ 4,5 m) incline
// la normale d'un angle propre, pour que les facettes accrochent la lumière différemment
// (le relief du rocher n'est plus un aplat). Même découpage que crystalColor.
vec3 crystalFacetNormal(vec3 p, vec3 n)
{
    vec2 warp = vec2(lavaNoise(p.xz * 0.013 + p.y * 0.007), lavaNoise(p.zx * 0.011 - p.y * 0.009));
    vec3 qf = p * 0.22 + vec3(warp.y, warp.x, warp.y) * 0.8;
    vec3 cf = floor(qf);
    vec3 tilt = vec3(lavaHash(cf.xz + cf.y * 3.1), lavaHash(cf.zy + cf.x * 5.7), lavaHash(cf.yx + cf.z * 9.3)) - 0.5;
    return normalize(n + tilt * 0.55);
}

// Couleur de la lave au point (m, repère de rendu) et part en fusion (0..1, émissive).
// La croûte noire se fend et dérive lentement ; la lave en fusion va du rouge au jaune.
vec3 lavaColor(vec2 xz, float t, out float molten)
{
    vec2 flow = vec2(t * 0.35, t * 0.22);
    float warp = lavaFbm(xz * 0.015 + vec2(t * 0.01));
    float n = lavaFbm(xz * 0.06 + flow * 0.06 + warp * 2.0);
    molten = smoothstep(0.42, 0.62, n);
    float heat = lavaFbm(xz * 0.2 - flow * 0.1);
    vec3 hot = mix(vec3(0.95, 0.25, 0.03), vec3(1.0, 0.72, 0.18), heat);
    vec3 crust = vec3(0.07, 0.045, 0.035);
    return mix(crust, hot, molten);
}

// ─────────────────────────────────────────────────────────────────────────────
// EAU.6 — jonction mer / sable des côtes maritimes
//
// Le générateur verse le sable des côtes dans la couche « terre » (canal G) et
// force cette couche au bord de l'eau : la plage se lisait comme de la terre
// brune, avec une coupure nette au contact de l'eau. Ici, seulement dans une
// cellule qui a la mer (coastParams.y = 1 ; jamais au bord d'un lac) :
//   - sable sec : la couche terre des plages basses (≤ 1,5 à 3 m au-dessus de
//     l'eau) et peu pentues prend une teinte de sable clair (la texture garde
//     son grain) ;
//   - sable mouillé : sous la limite atteinte par les vagues (+ bande de
//     séchage irrégulière), le sol est plus sombre et plus lisse (reflets).
// Renvoie \p dryK (part de sable sec) et \p wetK (part de sol mouillé).
// ─────────────────────────────────────────────────────────────────────────────
void coastSand(vec3 worldPos, vec3 macroN, float dirtW, out float dryK, out float wetK)
{
    dryK = 0.0;
    wetK = 0.0;
    if (ubo.coastParams.y < 0.5)
        return;
    float h    = worldPos.y - ubo.coastParams.x;          // hauteur au-dessus de la mer (m)
    float n    = lavaNoise(worldPos.xz * 0.35);            // 0..1, bords irréguliers
    float gentle = smoothstep(0.80, 0.95, macroN.y);       // plages : pentes faibles
    // Bande étroite au-dessus de l'eau (≈ 1,5 à 3 m) : la plage au contact de la
    // mer, sans teinter les chemins des villes portuaires plus haut.
    dryK = (1.0 - smoothstep(1.5, 3.0, h + (n - 0.5) * 0.8)) * dirtW * gentle;
    float wetTop = ubo.coastParams.z + 0.15 + (n - 0.5) * 0.12;
    wetK = 1.0 - smoothstep(wetTop - 0.10, wetTop + 0.10, h);
    // Playtest du 17/12/2026 (soir, « dents de scie sombres au pied des falaises, bande brun-noir
    // sur le sable ») : le sol mouillé assombrissait aussi les faces raides au ras de l'eau ; au
    // pied d'une falaise, les triangles de la heightmap y alternent raides et doux, d'où une
    // rangée de dents noires. Mouillé seulement là où les vagues montent (pentes douces), avec
    // une transition large et bruitée qui ne suit plus les arêtes des triangles.
    float beachSlope = smoothstep(0.55 + (n - 0.5) * 0.15, 0.85, macroN.y);
    wetK *= beachSlope;
}

// ─────────────────────────────────────────────────────────────────────────────
void main()
{
    // ── M34.3: Hole mask discard ──────────────────────────────────────────────
    // Sample the R8 hole mask. Value 0 = hole (discard), 1 = solid (keep).
    // Uses NEAREST sampler so each texel maps exactly to one terrain quad.
    float holeSolid = texture(uHoleMask, vUV).r;
    if (holeSolid < 0.5)
        discard;

    // ── Decode terrain macro normal ───────────────────────────────────────────
    // Normal map générée aux SOMMETS de la heightmap : centre de texel (cf. terrain.vert).
    vec2 nmSize = vec2(textureSize(uNormalMap, 0));
    vec3 macroN = normalize(texture(uNormalMap, (vUV * (nmSize - 1.0) + 0.5) / nmSize).rgb * 2.0 - 1.0);

    // ── Read splat weights and normalise (Σ = 1) ─────────────────────────────
    vec4 splat     = texture(uSplatMap, vUV);
    float totalW   = splat.r + splat.g + splat.b + splat.a;
    vec4  w        = splat / max(totalW, 1e-6);

    // ── Per-layer tiling ──────────────────────────────────────────────────────
    float tilingGrass = ubo.layerTiling.x;
    float tilingDirt  = ubo.layerTiling.y;
    float tilingRock  = ubo.layerTiling.z;
    float tilingSnow  = ubo.layerTiling.w;
    // v1.0.123 — canal A = lave (Enfers) : couleur procédurale au lieu de la neige.
    bool  lavaMode = ubo.terrainOrigin.z > 0.5 && ubo.terrainOrigin.z < 1.5;
    // v1.0.141 — canal A = cristal bleu là où la roche est aussi présente (peinture du
    // rocher de l'Oracle : roche 0,45 + A 0,55) ; la pierre blanche des escaliers (A 0,95,
    // roche 0,05) et la neige pure restent blanches.
    bool  crystalMode = ubo.terrainOrigin.z > 1.5 && ubo.terrainOrigin.z < 2.5;
    // Lore v1.0.149 — canal A = régolithe de la Lune (poussière claire, gris chaud) ; la terre
    // et la roche du kit y sont désaturées vers un gris ocre (pas de rouge-brun terrestre).
    bool  lunarMode = ubo.terrainOrigin.z > 2.5;
    float crystalK = crystalMode ? clamp((w.b - 0.1) * 4.0, 0.0, 1.0) : 0.0;
    // Playtest FAL-01 (20/12/2026, « falaises blanches à facettes, sans texture de roche, presque
    // aussi claires que le ciel ») : le générateur peint les parois de craie dans la couche neige
    // (seule couche claire) ; sur une pente raide et sous la limite des neiges, cette couche est
    // rendue en CRAIE : grain et relief de la roche, crème moins éclatant, strates horizontales et
    // lits de silex sombres.
    float chalkK = (!lavaMode && !lunarMode && !crystalMode)
        ? (1.0 - smoothstep(0.72, 0.92, macroN.y)) * (1.0 - smoothstep(1800.0, 2300.0, vWorldPos.y)) : 0.0;
    vec3  crystalAlb = crystalK > 0.0 ? crystalColor(vWorldPos) : vec3(0.0);
    float molten   = 0.0;
    vec3  lavaAlb  = lavaMode ? lavaColor(vWorldPos.xz, ubo.terrainOrigin.w, molten) : vec3(0.0);

    // ── Sample and blend albedo (triplanar per layer) ─────────────────────────
    vec3 albedo = vec3(0.0);
    albedo += triplanarSample(uAlbedoArray, 0.0, vWorldPos + vec3(ubo.texOffsetX.x, 0.0, ubo.texOffsetZ.x), macroN, tilingGrass).rgb * w.r;
    albedo += triplanarSample(uAlbedoArray, 1.0, vWorldPos + vec3(ubo.texOffsetX.y, 0.0, ubo.texOffsetZ.y), macroN, tilingDirt ).rgb * w.g;
    albedo += triplanarSample(uAlbedoArray, 2.0, vWorldPos + vec3(ubo.texOffsetX.z, 0.0, ubo.texOffsetZ.z), macroN, tilingRock ).rgb * w.b;
    if (lunarMode)
    {
        // Terre et roche du kit : luminance gardée (grain), teinte gris ocre.
        float lum = dot(albedo, vec3(0.299, 0.587, 0.114));
        albedo = mix(albedo, vec3(0.70, 0.66, 0.60) * (0.35 + 1.1 * lum), 0.8);
    }
    vec3 regolith = vec3(0.0);
    if (lunarMode)
    {
        float rn = lavaNoise(vWorldPos.xz * 0.21) * 0.6 + lavaNoise(vWorldPos.xz * 1.7) * 0.4;
        regolith = vec3(0.66, 0.63, 0.58) * (0.82 + 0.32 * rn);
    }
    vec3 chalkAlb = vec3(0.0);
    if (chalkK > 0.0 && w.a > 0.0)
    {
        vec3 rockAlb = triplanarSample(uAlbedoArray, 2.0, vWorldPos + vec3(ubo.texOffsetX.z, 0.0, ubo.texOffsetZ.z), macroN, tilingRock).rgb;
        float lumR = dot(rockAlb, vec3(0.299, 0.587, 0.114));
        float warpY = vWorldPos.y + (lavaNoise(vWorldPos.xz * 0.05) - 0.5) * 3.0;
        float strata = 0.90 + 0.10 * sin(warpY * 2.3);
        float flint = 1.0 - 0.32 * smoothstep(0.93, 0.995, sin(warpY * 0.85 + 1.3));
        chalkAlb = vec3(0.78, 0.76, 0.69) * (0.55 + 0.55 * lumR) * strata * flint;
    }
    albedo += (lavaMode ? lavaAlb
                        : (lunarMode ? regolith
                                     : mix(mix(triplanarSample(uAlbedoArray, 3.0, vWorldPos + vec3(ubo.texOffsetX.w, 0.0, ubo.texOffsetZ.w), macroN, tilingSnow).rgb,
                                               chalkAlb, chalkK),
                                           crystalAlb, crystalK))) * w.a;
    float grassAmt = texture(uGrassMask, vUV).r * ubo.terrainParams.w;
    vec3 grassHue = vec3(0.88, 1.04, 0.82);
    albedo = mix(albedo, albedo * grassHue, clamp(grassAmt, 0.0, 1.0));
    // EAU.6 — sable sec / sable mouillé des côtes maritimes.
    float coastDry = 0.0, coastWet = 0.0;
    if (!lavaMode && !lunarMode)
        coastSand(vWorldPos, macroN, w.g, coastDry, coastWet);
    {
        float lum = dot(albedo, vec3(0.299, 0.587, 0.114));
        vec3 sandCol = vec3(0.76, 0.69, 0.53) * (0.55 + 0.9 * lum);   // garde le grain de la texture
        albedo = mix(albedo, sandCol, coastDry * 0.65);
        albedo *= mix(1.0, 0.74, coastWet);                             // sol mouillé : plus sombre (17/12 : 0,62 → 0,74, bande moins noire)
    }
    // Fallback World Editor : orange vif quand aucune couche splat n'a de texture utilisateur.
    // Les sorties normal / ORM / velocity restent inchangees -> shading lambert
    // sur l'orange => relief lisible (orange clair cote soleil, sombre face opposee).
    if (pc.noUserTextures != 0) {
        outAlbedo = vec4(1.0, 0.55, 0.1, 1.0);
    } else {
        outAlbedo = vec4(albedo, 1.0);
    }

    // ── Sample and blend detail normals (triplanar per layer) ─────────────────
    // Detail normals are stored as RGB tangent-space normals (N * 0.5 + 0.5) ; triplanarNormal
    // les rend dans le repère du monde, comme macroN.
    vec3 detailN = vec3(0.0);
    detailN += triplanarNormal(0.0, vWorldPos + vec3(ubo.texOffsetX.x, 0.0, ubo.texOffsetZ.x), macroN, tilingGrass) * w.r;
    detailN += triplanarNormal(1.0, vWorldPos + vec3(ubo.texOffsetX.y, 0.0, ubo.texOffsetZ.y), macroN, tilingDirt) * w.g;
    detailN += triplanarNormal(2.0, vWorldPos + vec3(ubo.texOffsetX.z, 0.0, ubo.texOffsetZ.z), macroN, tilingRock) * w.b;
    // FAL-01 : la craie prend le relief de la roche (les facettes de la heightmap se lisent moins).
    detailN += ((lavaMode || lunarMode) ? macroN * 0.5 + 0.5
                         : mix(triplanarNormal(3.0, vWorldPos + vec3(ubo.texOffsetX.w, 0.0, ubo.texOffsetZ.w), macroN, tilingSnow),
                               triplanarNormal(2.0, vWorldPos + vec3(ubo.texOffsetX.z, 0.0, ubo.texOffsetZ.z), macroN, tilingRock),
                               chalkK)) * w.a;
    // Decode blended detail normal and combine with macro normal
    vec3 detailNWorld = normalize(detailN * 2.0 - 1.0);
    vec3 blendedN     = normalize(macroN + detailNWorld);
    // Playtest ORA-04 : facettes du cristal (rocher de l'Oracle) inclinées une à une.
    if (crystalK > 0.0)
        blendedN = normalize(mix(blendedN, crystalFacetNormal(vWorldPos, macroN), crystalK * w.a));
    outNormal = vec4(blendedN * 0.5 + 0.5, 1.0);

    // ── Sample and blend ORM (triplanar per layer) ────────────────────────────
    vec4 orm = vec4(0.0);
    orm += triplanarSample(uORMArray, 0.0, vWorldPos + vec3(ubo.texOffsetX.x, 0.0, ubo.texOffsetZ.x), macroN, tilingGrass) * w.r;
    orm += triplanarSample(uORMArray, 1.0, vWorldPos + vec3(ubo.texOffsetX.y, 0.0, ubo.texOffsetZ.y), macroN, tilingDirt ) * w.g;
    orm += triplanarSample(uORMArray, 2.0, vWorldPos + vec3(ubo.texOffsetX.z, 0.0, ubo.texOffsetZ.z), macroN, tilingRock ) * w.b;
    orm += (lavaMode ? vec4(1.0, mix(0.85, 0.45, molten), 0.0, 1.0)
                     : lunarMode ? vec4(1.0, 0.95, 0.0, 1.0)
                     : mix(mix(triplanarSample(uORMArray, 3.0, vWorldPos + vec3(ubo.texOffsetX.w, 0.0, ubo.texOffsetZ.w), macroN, tilingSnow),
                               triplanarSample(uORMArray, 2.0, vWorldPos + vec3(ubo.texOffsetX.z, 0.0, ubo.texOffsetZ.z), macroN, tilingRock),
                               chalkK),
                           vec4(0.9, 0.32, 0.0, 1.0), crystalK)) * w.a;
    // GBufferC.a = 1 − émission (1 partout sauf la lave en fusion, v1.0.123), avec une
    // lente pulsation de la lueur.
    float pulse    = 0.85 + 0.15 * sin(ubo.terrainOrigin.w * 1.7 + molten * 6.2831);
    float emissive = lavaMode ? clamp(w.a * molten * pulse, 0.0, 1.0) : 0.0;
    // Playtest ORA-04 (« la nuit, la base de l'édifice se confond avec le sol ») : très faible
    // lueur propre du cristal (≈ 20 % de son albedo après lighting.frag), invisible en plein
    // jour, qui détache la « colossale muraille bleue » du sable la nuit.
    if (crystalK > 0.0)
        emissive = max(emissive, 0.035 * crystalK * w.a);
    // EAU.6 — sol mouillé plus lisse (reflets du ciel sur le sable humide).
    orm.g = mix(orm.g, min(orm.g, 0.35), coastWet);
    outORM = vec4(orm.rgb, 1.0 - emissive);

    // ── Velocity for TAA reprojection ─────────────────────────────────────────
    vec2 prevNDC = vPrevClip.xy / max(vPrevClip.w, 1e-6);
    vec2 currNDC = vCurrClip.xy / max(vCurrClip.w, 1e-6);
    outVelocity  = vec4(currNDC - prevNDC, 0.0, 1.0);
}
