#version 450
// M34.1/M34.2: Terrain vertex shader — heightmap displacement + geomorphing.
//
// Vertex input:
//   location 0: vec2 inPatchLocal  — local XZ position in [0, kPatchQuads] (raw grid index)
//
// Descriptor set 0:
//   binding 0: sampler2D uHeightmap      (R16_UNORM)
//   binding 1: sampler2D uNormalMap      (RGBA8_UNORM, unused in vert)
//   binding 2: TerrainFrameUbo
//   binding 3: sampler2D uSplatMap       (RGBA8_UNORM, unused in vert)
//   binding 4: sampler2DArray uAlbedoArray (RGBA8_UNORM, unused in vert)
//   binding 5: sampler2DArray uNormalArray (RGBA8_UNORM, unused in vert)
//   binding 6: sampler2DArray uORMArray    (RGBA8_UNORM, unused in vert)
//
// Push constants (36 bytes):
//   vec2  patchOriginXZ  — world XZ of patch corner
//   float morphFactor    — geomorphing blend [0=currentLOD, 1=parentLOD]
//   int   lodLevel       — current LOD index (0..4)
//   int   noUserTextures — (frag)
//   float edgeLod × 4    — niveau effectif des patches voisins (RND-08)

layout(location = 0) in vec2 inPatchLocal;

// Per-frame uniform buffer
layout(set = 0, binding = 0) uniform sampler2D uHeightmap;
layout(set = 0, binding = 1) uniform sampler2D uNormalMap; // declared for set completeness

layout(set = 0, binding = 2) uniform TerrainFrameUbo {
    mat4  viewProj;       // current frame view-projection
    mat4  prevViewProj;   // previous frame view-projection (for TAA velocity)
    vec4  cameraPos;      // world camera position (xyz, w=unused)
    vec4  terrainParams;  // x=terrainSize, y=heightScale, z=vertStepWorld, w=grassMaskVisualStrength (frag)
    vec4  terrainOrigin;  // x=originX, y=originZ, z=unused, w=unused
    vec4  layerTiling;    // x=grass, y=dirt, z=rock, w=snow tiling (metres per tile)
    vec4  texOffsetX;  // décalage X du pavage par couche (m) : pavage en coordonnées globales
    vec4  texOffsetZ;  // décalage Z du pavage par couche (m)
    vec4  coastParams; // EAU.6 : x=niveau de la mer (m), y=1 si cellule maritime, z=montée max des vagues (m), w=0
} ubo;

layout(push_constant) uniform PC {
    float patchOriginX;
    float patchOriginZ;
    float morphFactor;
    int   lodLevel;
    int   noUserTextures; // 0 = rendu normal, 1 = fallback orange (frag uniquement). Aligne sur CPU.
    float edgeLodWest;    // niveau effectif (niveau + fondu) du voisin côté x = 0
    float edgeLodEast;    // côté x = 16
    float edgeLodSouth;   // côté z = 0
    float edgeLodNorth;   // côté z = 16
} pc;

// Outputs to fragment shader
layout(location = 0) out vec2 vUV;        // heightmap / normalmap UV in [0,1]
layout(location = 1) out vec3 vWorldPos;  // world position (for lighting)
layout(location = 2) out vec4 vPrevClip;  // previous clip position (for TAA)
layout(location = 3) out vec4 vCurrClip;  // current clip position (for TAA)

const float kPatchQuads = 16.0; // TerrainMesh.h
const int   kMaxLod     = 4;    // kTerrainLodCount - 1

// Hauteur normalisée du sommet fin `local` (indices 0..16 du patch).
//
// La heightmap est échantillonnée AUX SOMMETS (N échantillons pour N-1
// intervalles) : le sommet k doit lire le CENTRE du texel k, soit
// uvTexel = (uv * (N-1) + 0.5) / N. Sans cette correction, la lecture était
// décalée d'un demi-texel (≈ 2,4 m pour une cellule 2049² de 10 km) : le
// terrain affiché ne coïncidait pas avec la hauteur CPU (collision, pose au
// sol) et deux cellules voisines ne se raccordaient pas exactement.
float VertexHeight(vec2 local)
{
    vec2 world  = vec2(pc.patchOriginX, pc.patchOriginZ) + local * ubo.terrainParams.z;
    vec2 uv     = clamp((world - ubo.terrainOrigin.xy) / ubo.terrainParams.x, 0.0, 1.0);
    vec2 hmSize = vec2(textureSize(uHeightmap, 0));
    return textureLod(uHeightmap, (uv * (hmSize - 1.0) + 0.5) / hmSize, 0.0).r;
}

// Hauteur, à l'aplomb du sommet fin `local`, de la surface TRIANGULÉE de la grille de pas
// 2^level (triangles bl,tl,tr et bl,tr,br de TerrainMesh.cpp). Miroir de TerrainGridHeight
// (TerrainLodMorph.h, testé en CI) : modifier les deux ensemble.
float GridHeight(vec2 local, int level)
{
    float stepL = float(1 << level);
    vec2  base  = min(floor(local / stepL) * stepL, vec2(kPatchQuads - stepL));
    vec2  f     = (local - base) / stepL;
    vec2  s     = fract(f);
    if (s.x == 0.0 && s.y == 0.0)
        return VertexHeight(local); // sommet de cette grille
    float bl = VertexHeight(base);
    float tr = VertexHeight(base + vec2(stepL));
    if (f.y >= f.x)
    {
        float tl = VertexHeight(base + vec2(0.0, stepL));
        return bl + f.y * (tl - bl) + f.x * (tr - tl);
    }
    float br = VertexHeight(base + vec2(stepL, 0.0));
    return bl + f.x * (br - bl) + f.y * (tr - br);
}

void main()
{
    // Unpack terrain parameters from vec4 fields
    float terrainSize    = ubo.terrainParams.x;
    float heightScale    = ubo.terrainParams.y;
    float vertStepWorld  = ubo.terrainParams.z;
    float terrainOriginX = ubo.terrainOrigin.x;
    float terrainOriginZ = ubo.terrainOrigin.y;

    // World XZ position of this vertex. inPatchLocal est l'indice FIN du sommet
    // dans le patch (0..kPatchQuads) : les index buffers de LOD N ne retiennent que
    // les sommets multiples de 2^N, le patch couvre donc toujours la même surface.
    // (Multiplier aussi par stepMult étirait le patch 2^N fois : patches LOD ≥ 1
    // superposés à leurs voisins, relief faux à quelques dizaines de mètres.)
    float worldX = pc.patchOriginX + inPatchLocal.x * vertStepWorld;
    float worldZ = pc.patchOriginZ + inPatchLocal.y * vertStepWorld;

    // Heightmap UV (clamp to [0,1])
    vec2 uv;
    uv.x = clamp((worldX - terrainOriginX) / terrainSize, 0.0, 1.0);
    uv.y = clamp((worldZ - terrainOriginZ) / terrainSize, 0.0, 1.0);

    // Playtest RND-08 / FEY-18 (23/12/2026) — niveau effectif E = niveau + fondu. Sur un bord
    // partagé, le plus grossier des deux patches l'emporte (edgeLod = E des voisins) : les deux y
    // calculent la même hauteur, donc plus de fente dans le relief.
    float e = float(pc.lodLevel) + pc.morphFactor;
    if (inPatchLocal.x < 0.5)               e = max(e, pc.edgeLodWest);
    if (inPatchLocal.x > kPatchQuads - 0.5) e = max(e, pc.edgeLodEast);
    if (inPatchLocal.y < 0.5)               e = max(e, pc.edgeLodSouth);
    if (inPatchLocal.y > kPatchQuads - 0.5) e = max(e, pc.edgeLodNorth);
    int   level  = min(int(e), kMaxLod);
    float t      = e - float(level);
    float h      = GridHeight(inPatchLocal, level);
    if (t > 0.0)
        h = mix(h, GridHeight(inPatchLocal, level + 1), t);
    float worldY = h * heightScale;

    vec3 worldPos = vec3(worldX, worldY, worldZ);

    vUV       = uv;
    vWorldPos = worldPos;
    vCurrClip = ubo.viewProj     * vec4(worldPos, 1.0);
    vPrevClip = ubo.prevViewProj * vec4(worldPos, 1.0);

    gl_Position = vCurrClip;
}
