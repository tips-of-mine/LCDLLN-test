#include "src/client/render/terrain/TerrainRenderer.h"
#include "src/client/render/terrain/TerrainGrassDetail.h"
#include "src/client/render/terrain/TerrainLodMorph.h"
#include "src/shared/core/Config.h"
#include "src/shared/core/Log.h"
#include "src/shared/platform/FileSystem.h"

#include <vulkan/vulkan_core.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <functional>
#include <optional>

namespace engine::render::terrain
{
    namespace
    {
        /// Cache de pipelines PARTAGÉ par tous les TerrainRenderer (monde « Royaumes » :
        /// une instance par cellule chargée) : la 2e cellule et les suivantes ne
        /// recompilent pas les shaders terrain. Compté par référence ; main thread.
        VkPipelineCache g_terrainPipelineCache = VK_NULL_HANDLE;
        VkDevice        g_terrainPipelineCacheDevice = VK_NULL_HANDLE;
        uint32_t        g_terrainPipelineCacheRefs = 0;
    }

    // ─────────────────────────────────────────────────────────────────────────────
    // Framebuffer key comparison / hash
    // ─────────────────────────────────────────────────────────────────────────────

    bool TerrainRenderer::FramebufferKey::operator==(const FramebufferKey& o) const
    {
        if (renderPass != o.renderPass || width != o.width || height != o.height)
            return false;
        for (int i = 0; i < 5; ++i)
            if (views[i] != o.views[i]) return false;
        return true;
    }

    size_t TerrainRenderer::FramebufferKeyHash::operator()(const FramebufferKey& k) const
    {
        size_t h = reinterpret_cast<size_t>(k.renderPass);
        for (int i = 0; i < 5; ++i)
            h ^= reinterpret_cast<size_t>(k.views[i]) + 0x9e3779b9u + (h << 6) + (h >> 2);
        h ^= static_cast<size_t>(k.width)  * 0x45d9f3bu;
        h ^= static_cast<size_t>(k.height) * 0x2c6fe96eu;
        return h;
    }

    // ─────────────────────────────────────────────────────────────────────────────
    // Internal helpers
    // ─────────────────────────────────────────────────────────────────────────────
    namespace
    {
        uint32_t FindMemType(VkPhysicalDevice physDev,
                             uint32_t typeBits,
                             VkMemoryPropertyFlags desired)
        {
            VkPhysicalDeviceMemoryProperties props{};
            vkGetPhysicalDeviceMemoryProperties(physDev, &props);
            for (uint32_t i = 0; i < props.memoryTypeCount; ++i)
            {
                if ((typeBits & (1u << i)) &&
                    (props.memoryTypes[i].propertyFlags & desired) == desired)
                    return i;
            }
            return UINT32_MAX;
        }
    } // namespace

    // ─────────────────────────────────────────────────────────────────────────────
    // TerrainRenderer::Init
    // ─────────────────────────────────────────────────────────────────────────────

    bool TerrainRenderer::Init(VkDevice device, VkPhysicalDevice physDev,
                               const engine::core::Config& config,
                               const std::string& heightmapRelPath,
                               const std::string& splatmapRelPath,
                               const std::string& grassMaskRelPath,
                               const std::string& holeMaskRelPath,
                               const std::vector<std::string>& cliffMeshRelPaths,
                               VkFormat fmtA, VkFormat fmtB, VkFormat fmtC,
                               VkFormat fmtVelocity, VkFormat fmtDepth,
                               VkQueue queue, uint32_t queueFamilyIndex,
                               ShaderLoaderFn loadSpirv,
                               std::optional<float> terrainWorldSizeMetersOverride,
                               TerrainPreloadedData* preloaded)
    {
        m_grassMaskVisualStrength =
            static_cast<float>(config.GetDouble("render.terrain.grass_mask_visual_strength", 0.35));
        // v1.0.123 — Enfers : canal A du splat = lave lumineuse (zone.json générée).
        m_lavaLayer = config.GetBool("render.terrain.lava_layer", false);
        // v1.0.141 — rocher de l'Oracle : canal A rendu en cristal bleu sous la roche peinte.
        m_crystalLayer = !m_lavaLayer && config.GetBool("render.terrain.crystal_layer", false);
        // v1.0.149 — Lune : canal A du splat = régolithe (poussière lunaire claire, terrain.frag).
        m_lunarLayer = !m_lavaLayer && !m_crystalLayer && config.GetBool("render.terrain.lunar_layer", false);

        LOG_INFO(Render,
                 "[TerrainRenderer] Init begin (heightmap='{}' splatmap='{}' grassmask='{}' holemask='{}' cliffs={})",
                 heightmapRelPath, splatmapRelPath, grassMaskRelPath, holeMaskRelPath,
                 static_cast<uint32_t>(cliffMeshRelPaths.size()));
        if (terrainWorldSizeMetersOverride.has_value() && terrainWorldSizeMetersOverride.value() > 0.0f)
        {
            LOG_INFO(Render, "[TerrainRenderer] terrain.world_size overridden to {} m (World Editor / document)",
                     terrainWorldSizeMetersOverride.value());
        }

        if (device == VK_NULL_HANDLE || physDev == VK_NULL_HANDLE || !loadSpirv)
        {
            LOG_ERROR(Render, "[TerrainRenderer] Init: invalid parameters");
            return false;
        }

        // ── Read terrain config ───────────────────────────────────────────────────
        if (terrainWorldSizeMetersOverride.has_value() && terrainWorldSizeMetersOverride.value() > 0.0f)
        {
            m_terrainWorldSize = terrainWorldSizeMetersOverride.value();
        }
        else
        {
            m_terrainWorldSize = static_cast<float>(config.GetDouble("terrain.world_size", 1024.0));
        }
        m_heightScale      = static_cast<float>(config.GetDouble("terrain.height_scale", 200.0));
        m_terrainOriginX   = static_cast<float>(config.GetDouble("terrain.origin_x", -512.0));
        m_terrainOriginZ   = static_cast<float>(config.GetDouble("terrain.origin_z", -512.0));

        if (m_terrainWorldSize <= 0.0f)
        {
            LOG_ERROR(Render, "[TerrainRenderer] terrain.world_size must be > 0 (got {})",
                      m_terrainWorldSize);
            return false;
        }

        // ── Load heightmap from file (ou données préparées en tâche de fond) ──────
        if (preloaded != nullptr && !preloaded->heightmap.heights.empty())
        {
            m_heightmapData = std::move(preloaded->heightmap);
        }
        else
        {
            const std::string contentPath = config.GetString("paths.content", "game/data");
            const std::string fullPath    = contentPath + "/" + heightmapRelPath;

            if (!HeightmapLoader::LoadFromFile(fullPath, m_heightmapData))
            {
                LOG_WARN(Render,
                    "[TerrainRenderer] Heightmap '{}' not found — terrain will be flat placeholder",
                    heightmapRelPath);
                // Synthesise a 1025×1025 flat (zero) heightmap as fallback
                m_heightmapData.width  = 1025u;
                m_heightmapData.height = 1025u;
                m_heightmapData.heights.assign(1025u * 1025u, 0u);
            }
        }

        // vertStepWorld = mètres monde entre deux échantillons de la heightmap (LOD 0) :
        // la heightmap de N échantillons couvre world_size avec N-1 intervalles
        // (1025 → 1024, 2049 → 2048 pour les cellules de 10 km). Historiquement
        // figé à world_size / 1024, ce qui étirait toute autre résolution.
        if (m_heightmapData.width < 2u || m_heightmapData.height < 2u)
        {
            LOG_ERROR(Render, "[TerrainRenderer] Heightmap trop petite ({}x{})",
                      m_heightmapData.width, m_heightmapData.height);
            Destroy(device);
            return false;
        }
        m_vertStepWorld = m_terrainWorldSize / static_cast<float>(m_heightmapData.width - 1u);

        // ── Upload heightmap to GPU ───────────────────────────────────────────────
        if (!HeightmapLoader::UploadHeightmap(device, physDev, m_heightmapData,
                                              queue, queueFamilyIndex, m_heightmapGpu))
        {
            LOG_ERROR(Render, "[TerrainRenderer] Failed to upload heightmap to GPU");
            Destroy(device);
            return false;
        }

        // ── Generate & upload normal map ──────────────────────────────────────────
        // Normal map préparée en tâche de fond : utilisée seulement si elle a été
        // calculée avec la même échelle / le même pas que ce terrain.
        const bool preNormalOk = preloaded != nullptr
            && preloaded->normalPixels.size() == static_cast<size_t>(m_heightmapData.width) * m_heightmapData.height * 4u
            && std::fabs(preloaded->normalHeightScale - m_heightScale) <= 1e-3f
            && std::fabs(preloaded->normalVertStep - m_vertStepWorld) <= 1e-4f;
        if (!(preNormalOk
                ? HeightmapLoader::UploadNormalMap(device, physDev, preloaded->normalPixels,
                                                   m_heightmapData.width, m_heightmapData.height,
                                                   queue, queueFamilyIndex, m_normalMapGpu)
                : HeightmapLoader::GenerateAndUploadNormalMap(device, physDev, m_heightmapData,
                                                              m_heightScale, m_vertStepWorld,
                                                              queue, queueFamilyIndex, m_normalMapGpu)))
        {
            LOG_ERROR(Render, "[TerrainRenderer] Failed to generate/upload normal map");
            Destroy(device);
            return false;
        }

        // ── Generate patch mesh (shared vertex buffer + per-LOD index buffers) ────
        if (!TerrainMesh::Generate(device, physDev, m_meshGpu))
        {
            LOG_ERROR(Render, "[TerrainRenderer] Failed to generate terrain mesh");
            Destroy(device);
            return false;
        }

        // ── Initialise texture splatting (M34.2) ─────────────────────────────────
        if (!m_splatting.Init(device, physDev, config, splatmapRelPath, queue, queueFamilyIndex,
                              preloaded != nullptr ? &preloaded->splatFile : nullptr))
        {
            LOG_WARN(Render,
                "[TerrainRenderer] TerrainSplatting Init failed — terrain disabled");
            Destroy(device);
            return false;
        }

        // ── Ticket 010: grass / surface-detail mask (R8, aligned on splat UVs) ───
        {
            const uint32_t sw = m_splatting.GetSplatMapCpuWidth();
            const uint32_t sh = m_splatting.GetSplatMapCpuHeight();
            if (sw == 0u || sh == 0u)
            {
                LOG_ERROR(Render, "[TerrainRenderer] Grass mask: splat CPU dimensions invalid");
                Destroy(device);
                return false;
            }

            const std::string contentPath = config.GetString("paths.content", "game/data");
            const std::string fullGrassPath =
                grassMaskRelPath.empty() ? std::string() : (contentPath + "/" + grassMaskRelPath);

            bool loadedOk = false;
            const bool preGrass = preloaded != nullptr && preloaded->grassMask.width > 0u;
            if (preGrass)
                m_grassMaskData = std::move(preloaded->grassMask);
            if (preGrass
                || (!fullGrassPath.empty() && TerrainGrassDetail::LoadFromFile(fullGrassPath, m_grassMaskData)))
            {
                if (m_grassMaskData.width == sw && m_grassMaskData.height == sh)
                {
                    loadedOk = true;
                }
                else
                {
                    LOG_WARN(Render,
                             "[TerrainRenderer] Grass mask '{}' size {}×{} ≠ splat {}×{} — resetting to zeros",
                             grassMaskRelPath, m_grassMaskData.width, m_grassMaskData.height, sw, sh);
                }
            }
            else if (!grassMaskRelPath.empty())
            {
                LOG_WARN(Render, "[TerrainRenderer] Grass mask '{}' not found or invalid — zeros", grassMaskRelPath);
            }

            if (!loadedOk)
            {
                TerrainGrassDetail::GenerateZeros(sw, sh, m_grassMaskData);
            }

            if (!TerrainHoleMask::UploadToGpu(device, physDev, m_grassMaskData,
                                              queue, queueFamilyIndex, m_grassMaskGpu))
            {
                LOG_ERROR(Render, "[TerrainRenderer] Grass mask GPU upload failed");
                Destroy(device);
                return false;
            }
        }

        // ── M34.3: Load hole mask (graceful fallback if absent) ───────────────────
        {
            const std::string contentPath = config.GetString("paths.content", "game/data");
            const std::string fullPath    = contentPath + "/" + holeMaskRelPath;

            if (holeMaskRelPath.empty() ||
                !TerrainHoleMask::LoadFromFile(fullPath, m_holeMaskData))
            {
                // Playtest LOG-01 (15/12/2026) : aucun masque déclaré (chemin vide) est le cas
                // normal du monde en cellules : simple trace DEBUG, l'avertissement reste pour
                // un fichier déclaré mais introuvable.
                if (holeMaskRelPath.empty())
                    LOG_DEBUG(Render, "[TerrainRenderer] Pas de masque de trous : terrain plein");
                else
                    LOG_WARN(Render,
                        "[TerrainRenderer] Hole mask '{}' not found — using fully-solid fallback",
                        holeMaskRelPath);
                // Fallback: one entry per terrain quad, all solid (no holes).
                const uint32_t quadW = (m_heightmapData.width  > 0u) ? m_heightmapData.width  - 1u : 0u;
                const uint32_t quadH = (m_heightmapData.height > 0u) ? m_heightmapData.height - 1u : 0u;
                TerrainHoleMask::GenerateSolid(quadW, quadH, m_holeMaskData);
            }

            if (!TerrainHoleMask::UploadToGpu(device, physDev, m_holeMaskData,
                                               queue, queueFamilyIndex, m_holeMaskGpu))
            {
                LOG_ERROR(Render, "[TerrainRenderer] Hole mask GPU upload failed");
                Destroy(device);
                return false;
            }
        }

        // ── Build patch list ──────────────────────────────────────────────────────
        // Number of patches: (heightmap_pixels - 1) / kPatchQuads per axis
        m_patchCountX = (m_heightmapData.width  - 1u) / kPatchQuads;
        m_patchCountZ = (m_heightmapData.height - 1u) / kPatchQuads;
        const uint32_t totalPatches = m_patchCountX * m_patchCountZ;
        m_patches.resize(totalPatches);

        const float patchWorldSize = static_cast<float>(kPatchQuads) * m_vertStepWorld;

        for (uint32_t pz = 0; pz < m_patchCountZ; ++pz)
        {
            for (uint32_t px = 0; px < m_patchCountX; ++px)
            {
                TerrainPatchInfo& p = m_patches[pz * m_patchCountX + px];
                p.originX = m_terrainOriginX + static_cast<float>(px) * patchWorldSize;
                p.originZ = m_terrainOriginZ + static_cast<float>(pz) * patchWorldSize;
                p.centerX = p.originX + patchWorldSize * 0.5f;
                p.centerZ = p.originZ + patchWorldSize * 0.5f;
                p.indexX  = px;
                p.indexZ  = pz;

                // Compute Y bounds by sampling the 4 patch corners
                const uint32_t hx0 = px * kPatchQuads;
                const uint32_t hz0 = pz * kPatchQuads;
                const uint32_t hx1 = hx0 + kPatchQuads;
                const uint32_t hz1 = hz0 + kPatchQuads;

                const float h00 = m_heightmapData.Sample(hx0, hz0) * m_heightScale;
                const float h10 = m_heightmapData.Sample(hx1, hz0) * m_heightScale;
                const float h01 = m_heightmapData.Sample(hx0, hz1) * m_heightScale;
                const float h11 = m_heightmapData.Sample(hx1, hz1) * m_heightScale;

                p.minY = std::min({ h00, h10, h01, h11 });
                p.maxY = std::max({ h00, h10, h01, h11 });
                // Add a margin for interpolated heights between corners
                const float margin = m_heightScale * 0.05f;
                p.minY -= margin;
                p.maxY += margin;
            }
        }
        LOG_DEBUG(Render, "[TerrainRenderer] Patch list built: {}×{} = {} patches",
                  m_patchCountX, m_patchCountZ, totalPatches);

        // ── Create render pass ────────────────────────────────────────────────────
        {
            // 5 attachments: A, B, C, Velocity (color), Depth
            VkAttachmentDescription attachments[5]{};

            // Color attachments 0-3
            const VkFormat colorFmts[4] = { fmtA, fmtB, fmtC, fmtVelocity };
            for (int i = 0; i < 4; ++i)
            {
                attachments[i].format         = colorFmts[i];
                attachments[i].samples        = VK_SAMPLE_COUNT_1_BIT;
                attachments[i].loadOp         = VK_ATTACHMENT_LOAD_OP_CLEAR;
                attachments[i].storeOp        = VK_ATTACHMENT_STORE_OP_STORE;
                attachments[i].stencilLoadOp  = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
                attachments[i].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
                attachments[i].initialLayout  = VK_IMAGE_LAYOUT_UNDEFINED;
                attachments[i].finalLayout    = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            }
            // Depth attachment
            attachments[4].format         = fmtDepth;
            attachments[4].samples        = VK_SAMPLE_COUNT_1_BIT;
            attachments[4].loadOp         = VK_ATTACHMENT_LOAD_OP_CLEAR;
            attachments[4].storeOp        = VK_ATTACHMENT_STORE_OP_STORE;
            attachments[4].stencilLoadOp  = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            attachments[4].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            attachments[4].initialLayout  = VK_IMAGE_LAYOUT_UNDEFINED;
            attachments[4].finalLayout    = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

            VkAttachmentReference colorRefs[4]{};
            for (int i = 0; i < 4; ++i)
            {
                colorRefs[i].attachment = static_cast<uint32_t>(i);
                colorRefs[i].layout     = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            }
            VkAttachmentReference depthRef{};
            depthRef.attachment = 4;
            depthRef.layout     = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

            VkSubpassDescription subpass{};
            subpass.pipelineBindPoint       = VK_PIPELINE_BIND_POINT_GRAPHICS;
            subpass.colorAttachmentCount    = 4;
            subpass.pColorAttachments       = colorRefs;
            subpass.pDepthStencilAttachment = &depthRef;

            VkSubpassDependency dep{};
            dep.srcSubpass    = VK_SUBPASS_EXTERNAL;
            dep.dstSubpass    = 0;
            dep.srcStageMask  = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                                VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
            dep.dstStageMask  = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                                VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
            dep.srcAccessMask = 0;
            dep.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
                                VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

            VkRenderPassCreateInfo rpCI{};
            rpCI.sType           = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
            rpCI.attachmentCount = 5;
            rpCI.pAttachments    = attachments;
            rpCI.subpassCount    = 1;
            rpCI.pSubpasses      = &subpass;
            rpCI.dependencyCount = 1;
            rpCI.pDependencies   = &dep;

            if (vkCreateRenderPass(device, &rpCI, nullptr, &m_renderPass) != VK_SUCCESS ||
                m_renderPass == VK_NULL_HANDLE)
            {
                LOG_ERROR(Render, "[TerrainRenderer] vkCreateRenderPass failed");
                Destroy(device);
                return false;
            }

            // Variante LOAD (monde en cellules) : plusieurs terrains enchaînés dans la
            // même frame — seul le premier efface le GBuffer, les suivants conservent
            // le contenu (attachements déjà en layout attachement). Compatible avec
            // m_renderPass (mêmes formats / échantillons) : même pipeline.
            for (int i = 0; i < 4; ++i)
            {
                attachments[i].loadOp        = VK_ATTACHMENT_LOAD_OP_LOAD;
                attachments[i].initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            }
            attachments[4].loadOp        = VK_ATTACHMENT_LOAD_OP_LOAD;
            attachments[4].initialLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            // Le terrain précédent a ÉCRIT couleur + profondeur : dépendance mémoire
            // écriture → lecture/écriture (LOAD lit les attachements, test de profondeur).
            // Les dépendances n'entrent pas dans la compatibilité des render passes.
            dep.srcStageMask  = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                                VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
                                VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
            dep.dstStageMask  = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                                VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
                                VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
            dep.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
                                VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            dep.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT |
                                VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
                                VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
                                VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            if (vkCreateRenderPass(device, &rpCI, nullptr, &m_renderPassLoad) != VK_SUCCESS ||
                m_renderPassLoad == VK_NULL_HANDLE)
            {
                LOG_ERROR(Render, "[TerrainRenderer] vkCreateRenderPass (LOAD) failed");
                Destroy(device);
                return false;
            }
        }

        // ── Descriptor set layout ─────────────────────────────────────────────────
        {
            VkDescriptorSetLayoutBinding bindings[9]{};
            // binding 0: heightmap sampler (vertex + fragment)
            bindings[0].binding            = 0;
            bindings[0].descriptorType     = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            bindings[0].descriptorCount    = 1;
            bindings[0].stageFlags         = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
            // binding 1: normal map sampler (fragment)
            bindings[1].binding            = 1;
            bindings[1].descriptorType     = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            bindings[1].descriptorCount    = 1;
            bindings[1].stageFlags         = VK_SHADER_STAGE_FRAGMENT_BIT;
            // binding 2: per-frame UBO (vertex + fragment)
            bindings[2].binding            = 2;
            bindings[2].descriptorType     = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
            bindings[2].descriptorCount    = 1;
            bindings[2].stageFlags         = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
            // binding 3: splat map sampler (fragment) — R=grass,G=dirt,B=rock,A=snow
            bindings[3].binding            = 3;
            bindings[3].descriptorType     = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            bindings[3].descriptorCount    = 1;
            bindings[3].stageFlags         = VK_SHADER_STAGE_FRAGMENT_BIT;
            // binding 4: albedo texture array (fragment) — 4 layers
            bindings[4].binding            = 4;
            bindings[4].descriptorType     = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            bindings[4].descriptorCount    = 1;
            bindings[4].stageFlags         = VK_SHADER_STAGE_FRAGMENT_BIT;
            // binding 5: normal texture array (fragment) — 4 layers
            bindings[5].binding            = 5;
            bindings[5].descriptorType     = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            bindings[5].descriptorCount    = 1;
            bindings[5].stageFlags         = VK_SHADER_STAGE_FRAGMENT_BIT;
            // binding 6: ORM texture array (fragment) — 4 layers (R=AO, G=Roughness, B=Metallic)
            bindings[6].binding            = 6;
            bindings[6].descriptorType     = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            bindings[6].descriptorCount    = 1;
            bindings[6].stageFlags         = VK_SHADER_STAGE_FRAGMENT_BIT;
            // binding 7: hole mask (fragment) — R8_UNORM, 0=hole, 1=solid (M34.3)
            bindings[7].binding            = 7;
            bindings[7].descriptorType     = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            bindings[7].descriptorCount    = 1;
            bindings[7].stageFlags         = VK_SHADER_STAGE_FRAGMENT_BIT;
            // binding 8: grass / detail mask (fragment) — R8_UNORM, ticket 010
            bindings[8].binding            = 8;
            bindings[8].descriptorType     = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            bindings[8].descriptorCount    = 1;
            bindings[8].stageFlags         = VK_SHADER_STAGE_FRAGMENT_BIT;

            VkDescriptorSetLayoutCreateInfo dslCI{};
            dslCI.sType        = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
            dslCI.bindingCount = 9;
            dslCI.pBindings    = bindings;

            if (vkCreateDescriptorSetLayout(device, &dslCI, nullptr, &m_descSetLayout) != VK_SUCCESS)
            {
                LOG_ERROR(Render, "[TerrainRenderer] vkCreateDescriptorSetLayout failed");
                Destroy(device);
                return false;
            }
        }

        // ── Pipeline layout ───────────────────────────────────────────────────────
        {
            VkPushConstantRange pcRange{};
            pcRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
            pcRange.offset     = 0;
            pcRange.size       = sizeof(PushConstants); // 36 bytes (cf. struct PushConstants)

            VkPipelineLayoutCreateInfo plCI{};
            plCI.sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
            plCI.setLayoutCount         = 1;
            plCI.pSetLayouts            = &m_descSetLayout;
            plCI.pushConstantRangeCount = 1;
            plCI.pPushConstantRanges    = &pcRange;

            if (vkCreatePipelineLayout(device, &plCI, nullptr, &m_pipelineLayout) != VK_SUCCESS)
            {
                LOG_ERROR(Render, "[TerrainRenderer] vkCreatePipelineLayout failed");
                Destroy(device);
                return false;
            }
        }

        // ── Load shaders ──────────────────────────────────────────────────────────
        std::vector<uint32_t> vertSpirv = loadSpirv("shaders/terrain.vert.spv");
        std::vector<uint32_t> fragSpirv = loadSpirv("shaders/terrain.frag.spv");

        if (vertSpirv.empty() || fragSpirv.empty())
        {
            LOG_WARN(Render,
                "[TerrainRenderer] terrain shaders not found (vert={} frag={}) — skipping Init",
                vertSpirv.empty() ? "MISSING" : "OK",
                fragSpirv.empty() ? "MISSING" : "OK");
            // Graceful skip: terrain disabled if shaders are absent
            Destroy(device);
            return false;
        }

        VkShaderModule vertMod = VK_NULL_HANDLE, fragMod = VK_NULL_HANDLE;
        {
            VkShaderModuleCreateInfo smCI{};
            smCI.sType    = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
            smCI.codeSize = vertSpirv.size() * sizeof(uint32_t);
            smCI.pCode    = vertSpirv.data();
            if (vkCreateShaderModule(device, &smCI, nullptr, &vertMod) != VK_SUCCESS)
            {
                LOG_ERROR(Render, "[TerrainRenderer] vkCreateShaderModule (vert) failed");
                Destroy(device);
                return false;
            }
            smCI.codeSize = fragSpirv.size() * sizeof(uint32_t);
            smCI.pCode    = fragSpirv.data();
            if (vkCreateShaderModule(device, &smCI, nullptr, &fragMod) != VK_SUCCESS)
            {
                LOG_ERROR(Render, "[TerrainRenderer] vkCreateShaderModule (frag) failed");
                vkDestroyShaderModule(device, vertMod, nullptr);
                Destroy(device);
                return false;
            }
        }

        // ── Create pipeline ───────────────────────────────────────────────────────
        {
            VkPipelineShaderStageCreateInfo stages[2]{};
            stages[0].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            stages[0].stage  = VK_SHADER_STAGE_VERTEX_BIT;
            stages[0].module = vertMod;
            stages[0].pName  = "main";
            stages[1].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            stages[1].stage  = VK_SHADER_STAGE_FRAGMENT_BIT;
            stages[1].module = fragMod;
            stages[1].pName  = "main";

            // Vertex input: binding 0, stride=sizeof(TerrainVertex), per-vertex
            VkVertexInputBindingDescription vertBinding{};
            vertBinding.binding   = 0;
            vertBinding.stride    = sizeof(TerrainVertex); // 8 bytes
            vertBinding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

            VkVertexInputAttributeDescription vertAttr{};
            vertAttr.location = 0;
            vertAttr.binding  = 0;
            vertAttr.format   = VK_FORMAT_R32G32_SFLOAT;
            vertAttr.offset   = 0;

            VkPipelineVertexInputStateCreateInfo visCI{};
            visCI.sType                           = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
            visCI.vertexBindingDescriptionCount   = 1;
            visCI.pVertexBindingDescriptions      = &vertBinding;
            visCI.vertexAttributeDescriptionCount = 1;
            visCI.pVertexAttributeDescriptions    = &vertAttr;

            VkPipelineInputAssemblyStateCreateInfo iasCI{};
            iasCI.sType    = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
            iasCI.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

            VkPipelineViewportStateCreateInfo vpCI{};
            vpCI.sType         = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
            vpCI.viewportCount = 1;
            vpCI.scissorCount  = 1;

            VkPipelineRasterizationStateCreateInfo rasCI{};
            rasCI.sType       = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
            rasCI.polygonMode = VK_POLYGON_MODE_FILL;
            rasCI.cullMode    = VK_CULL_MODE_BACK_BIT;
            // Winding terrain : le mesh de patch est genere CCW vu de dessus
            // (TerrainMesh.cpp : quads bl,tl,tr / bl,tr,br). Avec la matrice
            // PerspectiveVulkan qui inverse Y (m[5] = -t), un triangle CCW en
            // espace camera devient CCW en framebuffer Vulkan -> frontFace doit
            // etre COUNTER_CLOCKWISE pour que cullMode=BACK garde les patches.
            //
            // Historique : un "fix" anterieur (PR #427 follow-up) avait pose
            // frontFace=CLOCKWISE en pensant corriger le commit ee181da. C'etait
            // le mauvais sens : tous les patches etaient backface-cull (terrain
            // invisible malgre kept=225 cote CPU). Confirme le 2026-05-14 par le
            // build de diagnostic render.terrain_debug_cull (cf.
            // docs/INVESTIGATION_terrain_invisible.md section 12) : cas 1
            // (cullMode=NONE) ET cas 2 (BACK + frontFace=CCW) rendent le terrain
            // visible. Le cas 2 est rendu permanent ici.
            rasCI.frontFace   = VK_FRONT_FACE_COUNTER_CLOCKWISE;
            rasCI.lineWidth   = 1.0f;

            VkPipelineMultisampleStateCreateInfo msCI{};
            msCI.sType               = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
            msCI.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

            VkPipelineDepthStencilStateCreateInfo dsCI{};
            dsCI.sType            = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
            dsCI.depthTestEnable  = VK_TRUE;
            dsCI.depthWriteEnable = VK_TRUE;
            dsCI.depthCompareOp   = VK_COMPARE_OP_LESS;

            // 4 color attachments (A, B, C, Velocity) — no blending
            VkPipelineColorBlendAttachmentState blendAtts[4]{};
            for (int i = 0; i < 4; ++i)
            {
                blendAtts[i].colorWriteMask =
                    VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                    VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
                blendAtts[i].blendEnable = VK_FALSE;
            }
            VkPipelineColorBlendStateCreateInfo cbCI{};
            cbCI.sType           = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
            cbCI.attachmentCount = 4;
            cbCI.pAttachments    = blendAtts;

            VkDynamicState dynStates[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
            VkPipelineDynamicStateCreateInfo dynCI{};
            dynCI.sType             = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
            dynCI.dynamicStateCount = 2;
            dynCI.pDynamicStates    = dynStates;

            VkGraphicsPipelineCreateInfo gpCI{};
            gpCI.sType               = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
            gpCI.stageCount          = 2;
            gpCI.pStages             = stages;
            gpCI.pVertexInputState   = &visCI;
            gpCI.pInputAssemblyState = &iasCI;
            gpCI.pViewportState      = &vpCI;
            gpCI.pRasterizationState = &rasCI;
            gpCI.pMultisampleState   = &msCI;
            gpCI.pDepthStencilState  = &dsCI;
            gpCI.pColorBlendState    = &cbCI;
            gpCI.pDynamicState       = &dynCI;
            gpCI.layout              = m_pipelineLayout;
            gpCI.renderPass          = m_renderPass;
            gpCI.subpass             = 0;

            const VkResult pipeRes =
                vkCreateGraphicsPipelines(device, AcquirePipelineCache(device), 1, &gpCI, nullptr, &m_pipeline);

            vkDestroyShaderModule(device, vertMod, nullptr);
            vkDestroyShaderModule(device, fragMod, nullptr);

            if (pipeRes != VK_SUCCESS || m_pipeline == VK_NULL_HANDLE)
            {
                LOG_ERROR(Render, "[TerrainRenderer] vkCreateGraphicsPipelines failed");
                Destroy(device);
                return false;
            }
        }

        // ── Create descriptor pool ────────────────────────────────────────────────
        {
            VkDescriptorPoolSize poolSizes[2]{};
            poolSizes[0].type            = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            // heightmap + normalmap + splatmap + albedoArr + normalArr + ormArr + holeMask + grassMask
            poolSizes[0].descriptorCount = 8;
            poolSizes[1].type            = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
            poolSizes[1].descriptorCount = 1;

            VkDescriptorPoolCreateInfo dpCI{};
            dpCI.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
            dpCI.maxSets       = 1;
            dpCI.poolSizeCount = 2;
            dpCI.pPoolSizes    = poolSizes;

            if (vkCreateDescriptorPool(device, &dpCI, nullptr, &m_descPool) != VK_SUCCESS)
            {
                LOG_ERROR(Render, "[TerrainRenderer] vkCreateDescriptorPool failed");
                Destroy(device);
                return false;
            }

            VkDescriptorSetAllocateInfo dsAI{};
            dsAI.sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
            dsAI.descriptorPool     = m_descPool;
            dsAI.descriptorSetCount = 1;
            dsAI.pSetLayouts        = &m_descSetLayout;

            if (vkAllocateDescriptorSets(device, &dsAI, &m_descSet) != VK_SUCCESS)
            {
                LOG_ERROR(Render, "[TerrainRenderer] vkAllocateDescriptorSets failed");
                Destroy(device);
                return false;
            }
        }

        // ── Create per-frame UBO ──────────────────────────────────────────────────
        {
            const VkDeviceSize uboSize = sizeof(FrameUbo);
            VkBufferCreateInfo bi{};
            bi.sType       = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
            bi.size        = uboSize;
            bi.usage       = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
            bi.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

            if (vkCreateBuffer(device, &bi, nullptr, &m_uboBuffer) != VK_SUCCESS)
            {
                LOG_ERROR(Render, "[TerrainRenderer] vkCreateBuffer (UBO) failed");
                Destroy(device);
                return false;
            }

            VkMemoryRequirements req{};
            vkGetBufferMemoryRequirements(device, m_uboBuffer, &req);

            const uint32_t memType = FindMemType(physDev, req.memoryTypeBits,
                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            if (memType == UINT32_MAX)
            {
                LOG_ERROR(Render, "[TerrainRenderer] No HOST_VISIBLE memory for UBO");
                Destroy(device);
                return false;
            }

            VkMemoryAllocateInfo ai{};
            ai.sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
            ai.allocationSize  = req.size;
            ai.memoryTypeIndex = memType;

            if (vkAllocateMemory(device, &ai, nullptr, &m_uboMemory) != VK_SUCCESS)
            {
                LOG_ERROR(Render, "[TerrainRenderer] vkAllocateMemory (UBO) failed");
                Destroy(device);
                return false;
            }

            if (vkBindBufferMemory(device, m_uboBuffer, m_uboMemory, 0) != VK_SUCCESS)
            {
                LOG_ERROR(Render, "[TerrainRenderer] vkBindBufferMemory (UBO) failed");
                Destroy(device);
                return false;
            }
        }

        // ── Write descriptor set ──────────────────────────────────────────────────
        {
            VkDescriptorImageInfo heightmapInfo{};
            heightmapInfo.sampler     = m_heightmapGpu.sampler;
            heightmapInfo.imageView   = m_heightmapGpu.view;
            heightmapInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

            VkDescriptorImageInfo normalmapInfo{};
            normalmapInfo.sampler     = m_normalMapGpu.sampler;
            normalmapInfo.imageView   = m_normalMapGpu.view;
            normalmapInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

            VkDescriptorBufferInfo uboInfo{};
            uboInfo.buffer = m_uboBuffer;
            uboInfo.offset = 0;
            uboInfo.range  = sizeof(FrameUbo);

            VkDescriptorImageInfo splatmapInfo{};
            splatmapInfo.sampler     = m_splatting.GetSplatMap().sampler;
            splatmapInfo.imageView   = m_splatting.GetSplatMap().view;
            splatmapInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

            VkDescriptorImageInfo albedoArrayInfo{};
            albedoArrayInfo.sampler     = m_splatting.GetAlbedoArray().sampler;
            albedoArrayInfo.imageView   = m_splatting.GetAlbedoArray().view;
            albedoArrayInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

            VkDescriptorImageInfo normalArrayInfo{};
            normalArrayInfo.sampler     = m_splatting.GetNormalArray().sampler;
            normalArrayInfo.imageView   = m_splatting.GetNormalArray().view;
            normalArrayInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

            VkDescriptorImageInfo ormArrayInfo{};
            ormArrayInfo.sampler     = m_splatting.GetORMArray().sampler;
            ormArrayInfo.imageView   = m_splatting.GetORMArray().view;
            ormArrayInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

            // M34.3: hole mask descriptor info (binding 7)
            VkDescriptorImageInfo holeMaskInfo{};
            holeMaskInfo.sampler     = m_holeMaskGpu.sampler;
            holeMaskInfo.imageView   = m_holeMaskGpu.view;
            holeMaskInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

            VkDescriptorImageInfo grassMaskInfo{};
            grassMaskInfo.sampler     = m_grassMaskGpu.sampler;
            grassMaskInfo.imageView   = m_grassMaskGpu.view;
            grassMaskInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

            VkWriteDescriptorSet writes[9]{};
            writes[0].sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[0].dstSet          = m_descSet;
            writes[0].dstBinding      = 0;
            writes[0].descriptorCount = 1;
            writes[0].descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            writes[0].pImageInfo      = &heightmapInfo;

            writes[1].sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[1].dstSet          = m_descSet;
            writes[1].dstBinding      = 1;
            writes[1].descriptorCount = 1;
            writes[1].descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            writes[1].pImageInfo      = &normalmapInfo;

            writes[2].sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[2].dstSet          = m_descSet;
            writes[2].dstBinding      = 2;
            writes[2].descriptorCount = 1;
            writes[2].descriptorType  = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
            writes[2].pBufferInfo     = &uboInfo;

            writes[3].sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[3].dstSet          = m_descSet;
            writes[3].dstBinding      = 3;
            writes[3].descriptorCount = 1;
            writes[3].descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            writes[3].pImageInfo      = &splatmapInfo;

            writes[4].sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[4].dstSet          = m_descSet;
            writes[4].dstBinding      = 4;
            writes[4].descriptorCount = 1;
            writes[4].descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            writes[4].pImageInfo      = &albedoArrayInfo;

            writes[5].sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[5].dstSet          = m_descSet;
            writes[5].dstBinding      = 5;
            writes[5].descriptorCount = 1;
            writes[5].descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            writes[5].pImageInfo      = &normalArrayInfo;

            writes[6].sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[6].dstSet          = m_descSet;
            writes[6].dstBinding      = 6;
            writes[6].descriptorCount = 1;
            writes[6].descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            writes[6].pImageInfo      = &ormArrayInfo;

            // binding 7: hole mask (M34.3)
            writes[7].sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[7].dstSet          = m_descSet;
            writes[7].dstBinding      = 7;
            writes[7].descriptorCount = 1;
            writes[7].descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            writes[7].pImageInfo      = &holeMaskInfo;

            writes[8].sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[8].dstSet          = m_descSet;
            writes[8].dstBinding      = 8;
            writes[8].descriptorCount = 1;
            writes[8].descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            writes[8].pImageInfo      = &grassMaskInfo;

            vkUpdateDescriptorSets(device, 9, writes, 0, nullptr);
        }

        // ── M34.3: Load cliff meshes ──────────────────────────────────────────────
        {
            const std::string contentPath = config.GetString("paths.content", "game/data");
            for (const std::string& relPath : cliffMeshRelPaths)
            {
                const std::string fullPath = contentPath + "/" + relPath;
                CliffMeshData data;
                if (!TerrainCliffMesh::LoadFromFile(fullPath, data))
                {
                    LOG_WARN(Render, "[TerrainRenderer] Cliff mesh '{}' skipped (load failed)", relPath);
                    continue;
                }

                CliffMeshGpu gpu;
                if (!TerrainCliffMesh::UploadToGpu(device, physDev, data, gpu))
                {
                    LOG_WARN(Render, "[TerrainRenderer] Cliff mesh '{}' skipped (GPU upload failed)", relPath);
                    continue;
                }

                m_cliffMeshes.push_back(gpu);
                LOG_DEBUG(Render, "[TerrainRenderer] Cliff mesh '{}' loaded (slot {})",
                          relPath, static_cast<uint32_t>(m_cliffMeshes.size()) - 1u);
            }
            LOG_INFO(Render, "[TerrainRenderer] Cliff meshes loaded: {}/{} OK",
                     static_cast<uint32_t>(m_cliffMeshes.size()),
                     static_cast<uint32_t>(cliffMeshRelPaths.size()));
        }

        // ── M34.3: Create cliff pipeline ─────────────────────────────────────────
        // Only create the cliff pipeline when there are cliff meshes to render.
        if (!m_cliffMeshes.empty())
        {
            // Descriptor set layout for cliff pipeline:
            //   binding 0: CliffFrameUbo (vert + frag)
            //   binding 1: cliff albedo sampler2D (frag)
            VkDescriptorSetLayoutBinding cliffBindings[2]{};
            cliffBindings[0].binding            = 0;
            cliffBindings[0].descriptorType     = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
            cliffBindings[0].descriptorCount    = 1;
            cliffBindings[0].stageFlags         = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
            cliffBindings[1].binding            = 1;
            cliffBindings[1].descriptorType     = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            cliffBindings[1].descriptorCount    = 1;
            cliffBindings[1].stageFlags         = VK_SHADER_STAGE_FRAGMENT_BIT;

            VkDescriptorSetLayoutCreateInfo cliffDslCI{};
            cliffDslCI.sType        = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
            cliffDslCI.bindingCount = 2;
            cliffDslCI.pBindings    = cliffBindings;

            if (vkCreateDescriptorSetLayout(device, &cliffDslCI, nullptr, &m_cliffDescSetLayout) != VK_SUCCESS)
            {
                LOG_ERROR(Render, "[TerrainRenderer] vkCreateDescriptorSetLayout (cliff) failed");
                Destroy(device);
                return false;
            }

            // Pipeline layout (no push constants for cliff pipeline)
            VkPipelineLayoutCreateInfo cliffPlCI{};
            cliffPlCI.sType          = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
            cliffPlCI.setLayoutCount = 1;
            cliffPlCI.pSetLayouts    = &m_cliffDescSetLayout;

            if (vkCreatePipelineLayout(device, &cliffPlCI, nullptr, &m_cliffPipelineLayout) != VK_SUCCESS)
            {
                LOG_ERROR(Render, "[TerrainRenderer] vkCreatePipelineLayout (cliff) failed");
                Destroy(device);
                return false;
            }

            // Descriptor pool for cliff pipeline
            VkDescriptorPoolSize cliffPoolSizes[2]{};
            cliffPoolSizes[0].type            = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
            cliffPoolSizes[0].descriptorCount = 1;
            cliffPoolSizes[1].type            = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            cliffPoolSizes[1].descriptorCount = 1;

            VkDescriptorPoolCreateInfo cliffDpCI{};
            cliffDpCI.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
            cliffDpCI.maxSets       = 1;
            cliffDpCI.poolSizeCount = 2;
            cliffDpCI.pPoolSizes    = cliffPoolSizes;

            if (vkCreateDescriptorPool(device, &cliffDpCI, nullptr, &m_cliffDescPool) != VK_SUCCESS)
            {
                LOG_ERROR(Render, "[TerrainRenderer] vkCreateDescriptorPool (cliff) failed");
                Destroy(device);
                return false;
            }

            VkDescriptorSetAllocateInfo cliffDsAI{};
            cliffDsAI.sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
            cliffDsAI.descriptorPool     = m_cliffDescPool;
            cliffDsAI.descriptorSetCount = 1;
            cliffDsAI.pSetLayouts        = &m_cliffDescSetLayout;

            if (vkAllocateDescriptorSets(device, &cliffDsAI, &m_cliffDescSet) != VK_SUCCESS)
            {
                LOG_ERROR(Render, "[TerrainRenderer] vkAllocateDescriptorSets (cliff) failed");
                Destroy(device);
                return false;
            }

            // Cliff UBO (CliffFrameUbo: 128 bytes)
            {
                const VkDeviceSize uboSize = sizeof(CliffFrameUbo);
                VkBufferCreateInfo bi{};
                bi.sType       = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
                bi.size        = uboSize;
                bi.usage       = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
                bi.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

                if (vkCreateBuffer(device, &bi, nullptr, &m_cliffUboBuffer) != VK_SUCCESS)
                {
                    LOG_ERROR(Render, "[TerrainRenderer] vkCreateBuffer (cliff UBO) failed");
                    Destroy(device);
                    return false;
                }

                VkMemoryRequirements req{};
                vkGetBufferMemoryRequirements(device, m_cliffUboBuffer, &req);
                const uint32_t mt = FindMemType(physDev, req.memoryTypeBits,
                    VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
                if (mt == UINT32_MAX)
                {
                    LOG_ERROR(Render, "[TerrainRenderer] No HOST_VISIBLE memory for cliff UBO");
                    Destroy(device);
                    return false;
                }

                VkMemoryAllocateInfo ai{};
                ai.sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
                ai.allocationSize  = req.size;
                ai.memoryTypeIndex = mt;
                if (vkAllocateMemory(device, &ai, nullptr, &m_cliffUboMemory) != VK_SUCCESS)
                {
                    LOG_ERROR(Render, "[TerrainRenderer] vkAllocateMemory (cliff UBO) failed");
                    Destroy(device);
                    return false;
                }
                vkBindBufferMemory(device, m_cliffUboBuffer, m_cliffUboMemory, 0);
            }

            // Cliff albedo placeholder: 1×1 grey-brown R8G8B8A8_UNORM texture (solid cliff rock)
            {
                // Create image
                VkImageCreateInfo ici{};
                ici.sType         = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
                ici.imageType     = VK_IMAGE_TYPE_2D;
                ici.format        = VK_FORMAT_R8G8B8A8_UNORM;
                ici.extent        = { 1u, 1u, 1u };
                ici.mipLevels     = 1u;
                ici.arrayLayers   = 1u;
                ici.samples       = VK_SAMPLE_COUNT_1_BIT;
                ici.tiling        = VK_IMAGE_TILING_LINEAR; // 1×1 can be LINEAR for simplicity
                ici.usage         = VK_IMAGE_USAGE_SAMPLED_BIT;
                ici.sharingMode   = VK_SHARING_MODE_EXCLUSIVE;
                ici.initialLayout = VK_IMAGE_LAYOUT_PREINITIALIZED;

                if (vkCreateImage(device, &ici, nullptr, &m_cliffAlbedoImage) != VK_SUCCESS)
                {
                    LOG_ERROR(Render, "[TerrainRenderer] vkCreateImage (cliff albedo) failed");
                    Destroy(device);
                    return false;
                }

                VkMemoryRequirements req{};
                vkGetImageMemoryRequirements(device, m_cliffAlbedoImage, &req);
                const uint32_t mt = FindMemType(physDev, req.memoryTypeBits,
                    VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
                if (mt == UINT32_MAX)
                {
                    LOG_ERROR(Render, "[TerrainRenderer] No HOST_VISIBLE memory for cliff albedo");
                    Destroy(device);
                    return false;
                }

                VkMemoryAllocateInfo ai{};
                ai.sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
                ai.allocationSize  = req.size;
                ai.memoryTypeIndex = mt;
                if (vkAllocateMemory(device, &ai, nullptr, &m_cliffAlbedoMemory) != VK_SUCCESS)
                {
                    LOG_ERROR(Render, "[TerrainRenderer] vkAllocateMemory (cliff albedo) failed");
                    Destroy(device);
                    return false;
                }
                vkBindImageMemory(device, m_cliffAlbedoImage, m_cliffAlbedoMemory, 0);

                // Write grey-brown pixel: R=120, G=110, B=100, A=255
                VkImageSubresource sub{};
                sub.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
                VkSubresourceLayout layout{};
                vkGetImageSubresourceLayout(device, m_cliffAlbedoImage, &sub, &layout);

                void* mapped = nullptr;
                vkMapMemory(device, m_cliffAlbedoMemory, layout.offset, 4u, 0, &mapped);
                const uint8_t pixel[4] = { 120u, 110u, 100u, 255u };
                std::memcpy(mapped, pixel, 4u);
                vkUnmapMemory(device, m_cliffAlbedoMemory);

                // Transition PREINITIALIZED → SHADER_READ_ONLY_OPTIMAL via one-time cmd
                // (reuse the OneTimeSubmit helper from TerrainHoleMask — but it's in an anon ns)
                // We do a simple manual submit here.
                {
                    VkCommandPoolCreateInfo poolCI{};
                    poolCI.sType            = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
                    poolCI.flags            = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
                    poolCI.queueFamilyIndex = queueFamilyIndex;
                    VkCommandPool tmpPool = VK_NULL_HANDLE;
                    vkCreateCommandPool(device, &poolCI, nullptr, &tmpPool);

                    VkCommandBufferAllocateInfo cbAI{};
                    cbAI.sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
                    cbAI.commandPool        = tmpPool;
                    cbAI.level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
                    cbAI.commandBufferCount = 1u;
                    VkCommandBuffer tmpCmd = VK_NULL_HANDLE;
                    vkAllocateCommandBuffers(device, &cbAI, &tmpCmd);

                    VkCommandBufferBeginInfo beg{};
                    beg.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
                    beg.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
                    vkBeginCommandBuffer(tmpCmd, &beg);

                    VkImageMemoryBarrier barrier{};
                    barrier.sType                           = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
                    barrier.oldLayout                       = VK_IMAGE_LAYOUT_PREINITIALIZED;
                    barrier.newLayout                       = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                    barrier.srcQueueFamilyIndex             = VK_QUEUE_FAMILY_IGNORED;
                    barrier.dstQueueFamilyIndex             = VK_QUEUE_FAMILY_IGNORED;
                    barrier.image                           = m_cliffAlbedoImage;
                    barrier.subresourceRange.aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT;
                    barrier.subresourceRange.baseMipLevel   = 0u;
                    barrier.subresourceRange.levelCount     = 1u;
                    barrier.subresourceRange.baseArrayLayer = 0u;
                    barrier.subresourceRange.layerCount     = 1u;
                    barrier.srcAccessMask                   = VK_ACCESS_HOST_WRITE_BIT;
                    barrier.dstAccessMask                   = VK_ACCESS_SHADER_READ_BIT;
                    vkCmdPipelineBarrier(tmpCmd,
                        VK_PIPELINE_STAGE_HOST_BIT,
                        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                        0, 0, nullptr, 0, nullptr, 1, &barrier);

                    vkEndCommandBuffer(tmpCmd);
                    VkSubmitInfo si{};
                    si.sType              = VK_STRUCTURE_TYPE_SUBMIT_INFO;
                    si.commandBufferCount = 1u;
                    si.pCommandBuffers    = &tmpCmd;
                    vkQueueSubmit(queue, 1u, &si, VK_NULL_HANDLE);
                    vkQueueWaitIdle(queue);
                    vkDestroyCommandPool(device, tmpPool, nullptr);
                }

                // Image view
                VkImageViewCreateInfo vci{};
                vci.sType                           = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
                vci.image                           = m_cliffAlbedoImage;
                vci.viewType                        = VK_IMAGE_VIEW_TYPE_2D;
                vci.format                          = VK_FORMAT_R8G8B8A8_UNORM;
                vci.subresourceRange.aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT;
                vci.subresourceRange.baseMipLevel   = 0u;
                vci.subresourceRange.levelCount     = 1u;
                vci.subresourceRange.baseArrayLayer = 0u;
                vci.subresourceRange.layerCount     = 1u;
                if (vkCreateImageView(device, &vci, nullptr, &m_cliffAlbedoView) != VK_SUCCESS)
                {
                    LOG_ERROR(Render, "[TerrainRenderer] vkCreateImageView (cliff albedo) failed");
                    Destroy(device);
                    return false;
                }

                // Sampler
                VkSamplerCreateInfo sci{};
                sci.sType        = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
                sci.magFilter    = VK_FILTER_LINEAR;
                sci.minFilter    = VK_FILTER_LINEAR;
                sci.mipmapMode   = VK_SAMPLER_MIPMAP_MODE_NEAREST;
                sci.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
                sci.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
                sci.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
                if (vkCreateSampler(device, &sci, nullptr, &m_cliffAlbedoSampler) != VK_SUCCESS)
                {
                    LOG_ERROR(Render, "[TerrainRenderer] vkCreateSampler (cliff albedo) failed");
                    Destroy(device);
                    return false;
                }
            }

            // Write cliff descriptor set
            {
                VkDescriptorBufferInfo cliffUboInfo{};
                cliffUboInfo.buffer = m_cliffUboBuffer;
                cliffUboInfo.offset = 0;
                cliffUboInfo.range  = sizeof(CliffFrameUbo);

                VkDescriptorImageInfo cliffAlbedoInfo{};
                cliffAlbedoInfo.sampler     = m_cliffAlbedoSampler;
                cliffAlbedoInfo.imageView   = m_cliffAlbedoView;
                cliffAlbedoInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

                VkWriteDescriptorSet cliffWrites[2]{};
                cliffWrites[0].sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                cliffWrites[0].dstSet          = m_cliffDescSet;
                cliffWrites[0].dstBinding      = 0;
                cliffWrites[0].descriptorCount = 1;
                cliffWrites[0].descriptorType  = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
                cliffWrites[0].pBufferInfo     = &cliffUboInfo;

                cliffWrites[1].sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                cliffWrites[1].dstSet          = m_cliffDescSet;
                cliffWrites[1].dstBinding      = 1;
                cliffWrites[1].descriptorCount = 1;
                cliffWrites[1].descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
                cliffWrites[1].pImageInfo      = &cliffAlbedoInfo;

                vkUpdateDescriptorSets(device, 2, cliffWrites, 0, nullptr);
            }

            // Load cliff shaders and create pipeline
            std::vector<uint32_t> cliffVertSpirv = loadSpirv("shaders/terrain_cliff.vert.spv");
            std::vector<uint32_t> cliffFragSpirv = loadSpirv("shaders/terrain_cliff.frag.spv");

            if (cliffVertSpirv.empty() || cliffFragSpirv.empty())
            {
                LOG_WARN(Render,
                    "[TerrainRenderer] Cliff shaders not found (vert={} frag={}) — cliff rendering disabled",
                    cliffVertSpirv.empty() ? "MISSING" : "OK",
                    cliffFragSpirv.empty() ? "MISSING" : "OK");
                // Cliff pipeline optional: no fatal error, meshes are loaded but won't draw.
            }
            else
            {
                VkShaderModule cliffVert = VK_NULL_HANDLE, cliffFrag = VK_NULL_HANDLE;
                {
                    VkShaderModuleCreateInfo smCI{};
                    smCI.sType    = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
                    smCI.codeSize = cliffVertSpirv.size() * sizeof(uint32_t);
                    smCI.pCode    = cliffVertSpirv.data();
                    vkCreateShaderModule(device, &smCI, nullptr, &cliffVert);

                    smCI.codeSize = cliffFragSpirv.size() * sizeof(uint32_t);
                    smCI.pCode    = cliffFragSpirv.data();
                    vkCreateShaderModule(device, &smCI, nullptr, &cliffFrag);
                }

                // Vertex input: CliffVertex layout (36 bytes per vertex)
                // location 0: vec3 position    (offset 0)
                // location 1: vec3 normal      (offset 12)
                // location 2: vec2 uv          (offset 24)
                // location 3: float blendWeight (offset 32)
                VkVertexInputBindingDescription cliffBinding{};
                cliffBinding.binding   = 0;
                cliffBinding.stride    = sizeof(CliffVertex); // 36 bytes
                cliffBinding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

                VkVertexInputAttributeDescription cliffAttribs[4]{};
                cliffAttribs[0] = { 0u, 0u, VK_FORMAT_R32G32B32_SFLOAT,  0u  }; // position
                cliffAttribs[1] = { 1u, 0u, VK_FORMAT_R32G32B32_SFLOAT,  12u }; // normal
                cliffAttribs[2] = { 2u, 0u, VK_FORMAT_R32G32_SFLOAT,     24u }; // uv
                cliffAttribs[3] = { 3u, 0u, VK_FORMAT_R32_SFLOAT,        32u }; // blendWeight

                VkPipelineVertexInputStateCreateInfo cliffVisCI{};
                cliffVisCI.sType                           = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
                cliffVisCI.vertexBindingDescriptionCount   = 1;
                cliffVisCI.pVertexBindingDescriptions      = &cliffBinding;
                cliffVisCI.vertexAttributeDescriptionCount = 4;
                cliffVisCI.pVertexAttributeDescriptions    = cliffAttribs;

                VkPipelineShaderStageCreateInfo cliffStages[2]{};
                cliffStages[0].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
                cliffStages[0].stage  = VK_SHADER_STAGE_VERTEX_BIT;
                cliffStages[0].module = cliffVert;
                cliffStages[0].pName  = "main";
                cliffStages[1].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
                cliffStages[1].stage  = VK_SHADER_STAGE_FRAGMENT_BIT;
                cliffStages[1].module = cliffFrag;
                cliffStages[1].pName  = "main";

                VkPipelineInputAssemblyStateCreateInfo cliffIas{};
                cliffIas.sType    = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
                cliffIas.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

                VkPipelineViewportStateCreateInfo cliffVp{};
                cliffVp.sType         = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
                cliffVp.viewportCount = 1;
                cliffVp.scissorCount  = 1;

                VkPipelineRasterizationStateCreateInfo cliffRas{};
                cliffRas.sType       = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
                cliffRas.polygonMode = VK_POLYGON_MODE_FILL;
                cliffRas.cullMode    = VK_CULL_MODE_BACK_BIT;
                // PR #427 follow-up : meme correction que pour le pipeline terrain principal
                // (ligne 528). Convention Vulkan LH +Z forward (ee181da) -> winding apparent
                // CW en clip space -> frontFace doit etre CLOCKWISE pour ne pas rejeter les
                // faces avant. La map de test n'a pas de cliffs (log "Cliff meshes loaded:
                // 0/0"), mais on aligne la cohérence pour les maps futures.
                cliffRas.frontFace   = VK_FRONT_FACE_CLOCKWISE;
                cliffRas.lineWidth   = 1.0f;

                VkPipelineMultisampleStateCreateInfo cliffMs{};
                cliffMs.sType                = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
                cliffMs.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

                VkPipelineDepthStencilStateCreateInfo cliffDs{};
                cliffDs.sType            = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
                cliffDs.depthTestEnable  = VK_TRUE;
                cliffDs.depthWriteEnable = VK_TRUE;
                cliffDs.depthCompareOp   = VK_COMPARE_OP_LESS;

                VkPipelineColorBlendAttachmentState cliffBlendAtts[4]{};
                for (int i = 0; i < 4; ++i)
                {
                    cliffBlendAtts[i].colorWriteMask =
                        VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                        VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
                    cliffBlendAtts[i].blendEnable = VK_FALSE;
                }
                VkPipelineColorBlendStateCreateInfo cliffCb{};
                cliffCb.sType           = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
                cliffCb.attachmentCount = 4;
                cliffCb.pAttachments    = cliffBlendAtts;

                VkDynamicState cliffDynStates[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
                VkPipelineDynamicStateCreateInfo cliffDyn{};
                cliffDyn.sType             = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
                cliffDyn.dynamicStateCount = 2;
                cliffDyn.pDynamicStates    = cliffDynStates;

                VkGraphicsPipelineCreateInfo cliffGpCI{};
                cliffGpCI.sType               = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
                cliffGpCI.stageCount          = 2;
                cliffGpCI.pStages             = cliffStages;
                cliffGpCI.pVertexInputState   = &cliffVisCI;
                cliffGpCI.pInputAssemblyState = &cliffIas;
                cliffGpCI.pViewportState      = &cliffVp;
                cliffGpCI.pRasterizationState = &cliffRas;
                cliffGpCI.pMultisampleState   = &cliffMs;
                cliffGpCI.pDepthStencilState  = &cliffDs;
                cliffGpCI.pColorBlendState    = &cliffCb;
                cliffGpCI.pDynamicState       = &cliffDyn;
                cliffGpCI.layout              = m_cliffPipelineLayout;
                cliffGpCI.renderPass          = m_renderPass;
                cliffGpCI.subpass             = 0;

                const VkResult cliffRes = vkCreateGraphicsPipelines(
                    device, VK_NULL_HANDLE, 1, &cliffGpCI, nullptr, &m_cliffPipeline);

                vkDestroyShaderModule(device, cliffVert, nullptr);
                vkDestroyShaderModule(device, cliffFrag, nullptr);

                if (cliffRes != VK_SUCCESS)
                {
                    LOG_WARN(Render, "[TerrainRenderer] vkCreateGraphicsPipelines (cliff) failed — cliff rendering disabled");
                    // Non-fatal: cliff meshes loaded but not rendered.
                }
                else
                {
                    LOG_INFO(Render, "[TerrainRenderer] Cliff pipeline OK");
                }
            }
        }

        LOG_INFO(Render, "[TerrainRenderer] Init OK ({}×{} patches, worldSize={} heightScale={})",
                 m_patchCountX, m_patchCountZ, m_terrainWorldSize, m_heightScale);
        return true;
    }

    bool TerrainRenderer::ReuploadGrassMaskFromCpuData(VkDevice device, VkPhysicalDevice physDev,
                                                       VkQueue queue, uint32_t queueFamilyIndex)
    {
        if (m_pipeline == VK_NULL_HANDLE || m_descSet == VK_NULL_HANDLE)
        {
            LOG_WARN(Render, "[TerrainRenderer] ReuploadGrassMaskFromCpuData: renderer not initialised");
            return false;
        }

        TerrainHoleMask::DestroyGpu(device, m_grassMaskGpu);
        if (!TerrainHoleMask::UploadToGpu(device, physDev, m_grassMaskData,
                                          queue, queueFamilyIndex, m_grassMaskGpu))
        {
            LOG_ERROR(Render, "[TerrainRenderer] ReuploadGrassMaskFromCpuData: GPU upload failed");
            return false;
        }

        VkDescriptorImageInfo grassMaskInfo{};
        grassMaskInfo.sampler     = m_grassMaskGpu.sampler;
        grassMaskInfo.imageView   = m_grassMaskGpu.view;
        grassMaskInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

        VkWriteDescriptorSet w{};
        w.sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        w.dstSet          = m_descSet;
        w.dstBinding      = 8;
        w.descriptorCount = 1;
        w.descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        w.pImageInfo      = &grassMaskInfo;
        vkUpdateDescriptorSets(device, 1, &w, 0, nullptr);
        return true;
    }

    // ─────────────────────────────────────────────────────────────────────────────
    // TerrainRenderer::SampleHeightAtWorldXZ
    // ─────────────────────────────────────────────────────────────────────────────

    float TerrainRenderer::SampleHeightAtWorldXZ(float worldX, float worldZ) const
    {
        // Heightmap absente (placeholder flat) -> sol a Y=0.
        if (m_heightmapData.heights.empty() || m_heightmapData.width == 0u || m_heightmapData.height == 0u)
            return 0.0f;
        if (m_terrainWorldSize <= 0.0f)
            return 0.0f;
        // Convertit la position monde XZ en coordonnees UV [0..1] dans la
        // heightmap. Edge-clamp : hors-terrain -> bord le plus proche.
        const float u = (worldX - m_terrainOriginX) / m_terrainWorldSize;
        const float v = (worldZ - m_terrainOriginZ) / m_terrainWorldSize;
        const float normalized = m_heightmapData.SampleBilinearNorm(u, v);
        return normalized * m_heightScale;
    }

    // ─────────────────────────────────────────────────────────────────────────────
    // TerrainRenderer::Destroy
    // ─────────────────────────────────────────────────────────────────────────────

    VkPipelineCache TerrainRenderer::AcquirePipelineCache(VkDevice device)
    {
        if (m_holdsPipelineCacheRef)
            return g_terrainPipelineCache;
        if (g_terrainPipelineCache != VK_NULL_HANDLE && g_terrainPipelineCacheDevice != device)
            return VK_NULL_HANDLE; // autre device (ne devrait pas arriver) : pas de cache
        if (g_terrainPipelineCache == VK_NULL_HANDLE)
        {
            VkPipelineCacheCreateInfo ci{};
            ci.sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO;
            if (vkCreatePipelineCache(device, &ci, nullptr, &g_terrainPipelineCache) != VK_SUCCESS)
            {
                g_terrainPipelineCache = VK_NULL_HANDLE;
                return VK_NULL_HANDLE;
            }
            g_terrainPipelineCacheDevice = device;
        }
        ++g_terrainPipelineCacheRefs;
        m_holdsPipelineCacheRef = true;
        return g_terrainPipelineCache;
    }

    void TerrainRenderer::ReleasePipelineCache(VkDevice device)
    {
        if (!m_holdsPipelineCacheRef)
            return;
        m_holdsPipelineCacheRef = false;
        if (g_terrainPipelineCacheRefs > 0u && --g_terrainPipelineCacheRefs == 0u
            && g_terrainPipelineCache != VK_NULL_HANDLE)
        {
            vkDestroyPipelineCache(device, g_terrainPipelineCache, nullptr);
            g_terrainPipelineCache = VK_NULL_HANDLE;
            g_terrainPipelineCacheDevice = VK_NULL_HANDLE;
        }
    }

    void TerrainRenderer::Destroy(VkDevice device)
    {
        InvalidateFramebufferCache(device);

        // ── M34.3: Cliff pipeline & resources ────────────────────────────────────
        for (CliffMeshGpu& gpu : m_cliffMeshes)
            TerrainCliffMesh::DestroyGpu(device, gpu);
        m_cliffMeshes.clear();

        if (m_cliffPipeline       != VK_NULL_HANDLE) { vkDestroyPipeline(device, m_cliffPipeline, nullptr);              m_cliffPipeline       = VK_NULL_HANDLE; }
        if (m_cliffPipelineLayout != VK_NULL_HANDLE) { vkDestroyPipelineLayout(device, m_cliffPipelineLayout, nullptr);  m_cliffPipelineLayout = VK_NULL_HANDLE; }
        if (m_cliffDescPool       != VK_NULL_HANDLE) { vkDestroyDescriptorPool(device, m_cliffDescPool, nullptr);        m_cliffDescPool       = VK_NULL_HANDLE; m_cliffDescSet = VK_NULL_HANDLE; }
        if (m_cliffDescSetLayout  != VK_NULL_HANDLE) { vkDestroyDescriptorSetLayout(device, m_cliffDescSetLayout, nullptr); m_cliffDescSetLayout = VK_NULL_HANDLE; }

        if (m_cliffUboBuffer != VK_NULL_HANDLE) { vkDestroyBuffer(device, m_cliffUboBuffer, nullptr); m_cliffUboBuffer = VK_NULL_HANDLE; }
        if (m_cliffUboMemory != VK_NULL_HANDLE) { vkFreeMemory(device, m_cliffUboMemory, nullptr);    m_cliffUboMemory = VK_NULL_HANDLE; }

        if (m_cliffAlbedoSampler != VK_NULL_HANDLE) { vkDestroySampler(device, m_cliffAlbedoSampler, nullptr);   m_cliffAlbedoSampler = VK_NULL_HANDLE; }
        if (m_cliffAlbedoView    != VK_NULL_HANDLE) { vkDestroyImageView(device, m_cliffAlbedoView, nullptr);    m_cliffAlbedoView    = VK_NULL_HANDLE; }
        if (m_cliffAlbedoImage   != VK_NULL_HANDLE) { vkDestroyImage(device, m_cliffAlbedoImage, nullptr);       m_cliffAlbedoImage   = VK_NULL_HANDLE; }
        if (m_cliffAlbedoMemory  != VK_NULL_HANDLE) { vkFreeMemory(device, m_cliffAlbedoMemory, nullptr);        m_cliffAlbedoMemory  = VK_NULL_HANDLE; }

        // ── Grass mask (010) + M34.3 hole mask ────────────────────────────────────
        TerrainHoleMask::DestroyGpu(device, m_grassMaskGpu);
        m_grassMaskData.mask.clear();
        TerrainHoleMask::DestroyGpu(device, m_holeMaskGpu);
        m_holeMaskData.mask.clear();

        // ── Terrain pipeline & resources ──────────────────────────────────────────
        if (m_pipeline       != VK_NULL_HANDLE) { vkDestroyPipeline(device, m_pipeline, nullptr);             m_pipeline       = VK_NULL_HANDLE; }
        if (m_pipelineLayout != VK_NULL_HANDLE) { vkDestroyPipelineLayout(device, m_pipelineLayout, nullptr); m_pipelineLayout = VK_NULL_HANDLE; }
        if (m_descPool       != VK_NULL_HANDLE) { vkDestroyDescriptorPool(device, m_descPool, nullptr);       m_descPool       = VK_NULL_HANDLE; m_descSet = VK_NULL_HANDLE; }
        if (m_descSetLayout  != VK_NULL_HANDLE) { vkDestroyDescriptorSetLayout(device, m_descSetLayout, nullptr); m_descSetLayout = VK_NULL_HANDLE; }
        if (m_renderPass     != VK_NULL_HANDLE) { vkDestroyRenderPass(device, m_renderPass, nullptr);         m_renderPass     = VK_NULL_HANDLE; }
        if (m_renderPassLoad != VK_NULL_HANDLE) { vkDestroyRenderPass(device, m_renderPassLoad, nullptr);     m_renderPassLoad = VK_NULL_HANDLE; }

        if (m_uboBuffer != VK_NULL_HANDLE) { vkDestroyBuffer(device, m_uboBuffer, nullptr); m_uboBuffer = VK_NULL_HANDLE; }
        if (m_uboMemory != VK_NULL_HANDLE) { vkFreeMemory(device, m_uboMemory, nullptr);    m_uboMemory = VK_NULL_HANDLE; }

        HeightmapLoader::DestroyHeightmap(device, m_heightmapGpu);
        HeightmapLoader::DestroyNormalMap(device, m_normalMapGpu);
        TerrainMesh::Destroy(device, m_meshGpu);
        m_splatting.Destroy(device);

        m_patches.clear();
        m_heightmapData.heights.clear();
        ReleasePipelineCache(device);

        LOG_INFO(Render, "[TerrainRenderer] Destroyed");
    }

    // ─────────────────────────────────────────────────────────────────────────────
    // TerrainRenderer::InvalidateFramebufferCache
    // ─────────────────────────────────────────────────────────────────────────────

    void TerrainRenderer::InvalidateFramebufferCache(VkDevice device)
    {
        for (auto& [key, fb] : m_fbCache)
            if (fb != VK_NULL_HANDLE) vkDestroyFramebuffer(device, fb, nullptr);
        m_fbCache.clear();
    }

    // ─────────────────────────────────────────────────────────────────────────────
    // TerrainRenderer::GetActualRenderedExtentX/Z
    // ─────────────────────────────────────────────────────────────────────────────
    // m_vertStepWorld = m_terrainWorldSize / (largeur - 1) (cf. Init), donc
    // l'etendue reellement maillee = m_patchCountX * kPatchQuads * m_vertStepWorld.
    // Egale a world_size quand (largeur - 1) est multiple de kPatchQuads (1025,
    // 2049) ; un peu moins sinon (256x256 : 15*16 = 240 intervalles sur 255).

    void TerrainRenderer::SetTextureWorldOrigin(double globalX, double globalZ)
    {
        m_texWorldOriginX = globalX;
        m_texWorldOriginZ = globalZ;
    }

    void TerrainRenderer::SetTerrainOrigin(float originX, float originZ)
    {
        m_terrainOriginX = originX;
        m_terrainOriginZ = originZ;
        const float patchWorldSize = static_cast<float>(kPatchQuads) * m_vertStepWorld;
        for (TerrainPatchInfo& p : m_patches)
        {
            p.originX = m_terrainOriginX + static_cast<float>(p.indexX) * patchWorldSize;
            p.originZ = m_terrainOriginZ + static_cast<float>(p.indexZ) * patchWorldSize;
            p.centerX = p.originX + patchWorldSize * 0.5f;
            p.centerZ = p.originZ + patchWorldSize * 0.5f;
        }
    }

    float TerrainRenderer::GetActualRenderedExtentX() const
    {
        return static_cast<float>(m_patchCountX) * static_cast<float>(kPatchQuads) * m_vertStepWorld;
    }

    float TerrainRenderer::GetActualRenderedExtentZ() const
    {
        return static_cast<float>(m_patchCountZ) * static_cast<float>(kPatchQuads) * m_vertStepWorld;
    }

    // ─────────────────────────────────────────────────────────────────────────────
    // TerrainRenderer::SetNoUserTexturesFallback
    // ─────────────────────────────────────────────────────────────────────────────

    void TerrainRenderer::SetNoUserTexturesFallback(bool enable)
    {
        if (m_noUserTextures != enable)
        {
            LOG_INFO(Render, "[TerrainRenderer] noUserTextures fallback: {} -> {}",
                m_noUserTextures ? 1 : 0, enable ? 1 : 0);
        }
        m_noUserTextures = enable;
    }

    // ─────────────────────────────────────────────────────────────────────────────
    // TerrainRenderer::Record
    // ─────────────────────────────────────────────────────────────────────────────

    void TerrainRenderer::Record(VkDevice device, VkCommandBuffer cmd,
                                 engine::render::Registry& registry,
                                 VkExtent2D extent,
                                 engine::render::ResourceId idA,
                                 engine::render::ResourceId idB,
                                 engine::render::ResourceId idC,
                                 engine::render::ResourceId idVelocity,
                                 engine::render::ResourceId idDepth,
                                 const float* prevViewProjMat4,
                                 const float* viewProjMat4,
                                 const engine::math::Vec3& cameraPos,
                                 const engine::math::Frustum& frustum)
    {
        if (m_pipeline == VK_NULL_HANDLE) return;
        if (extent.width == 0 || extent.height == 0) return;

        // ── Update per-frame UBO ──────────────────────────────────────────────────
        {
            FrameUbo ubo{};
            std::memcpy(ubo.viewProj,     viewProjMat4,     sizeof(ubo.viewProj));
            std::memcpy(ubo.prevViewProj, prevViewProjMat4, sizeof(ubo.prevViewProj));
            ubo.cameraPos[0] = cameraPos.x;
            ubo.cameraPos[1] = cameraPos.y;
            ubo.cameraPos[2] = cameraPos.z;
            ubo.cameraPos[3] = 0.0f;
            ubo.terrainParams[0] = m_terrainWorldSize;
            ubo.terrainParams[1] = m_heightScale;
            ubo.terrainParams[2] = m_vertStepWorld;
            ubo.terrainParams[3] = m_grassMaskVisualStrength;
            ubo.terrainOrigin[0] = m_terrainOriginX;
            ubo.terrainOrigin[1] = m_terrainOriginZ;
            // v1.0.123 — z = 1 si le canal A est la lave (Enfers), w = temps (s, cycle de
            // 600 s) pour l'animation de la croûte ; 0 / 0 ailleurs (rendu inchangé).
            // v1.0.141 — z = 2 : canal A = cristal bleu (rocher de l'Oracle).
            ubo.terrainOrigin[2] = m_lavaLayer ? 1.0f : (m_crystalLayer ? 2.0f : (m_lunarLayer ? 3.0f : 0.0f));
            ubo.terrainOrigin[3] = m_lavaLayer
                ? static_cast<float>(std::fmod(std::chrono::duration<double>(
                    std::chrono::steady_clock::now().time_since_epoch()).count(), 600.0))
                : 0.0f;
            ubo.layerTiling[0]   = m_splatting.GetLayerTiling(0); // grass
            ubo.layerTiling[1]   = m_splatting.GetLayerTiling(1); // dirt
            ubo.layerTiling[2]   = m_splatting.GetLayerTiling(2); // rock
            ubo.layerTiling[3]   = m_splatting.GetLayerTiling(3); // snow
            // Pavage en coordonnées globales : origine modulo tuile, calculé en double
            // (positions jusqu'à ±200 km) puis passé en float (< taille de tuile).
            for (int l = 0; l < 4; ++l)
            {
                const double t = std::max(0.1, static_cast<double>(ubo.layerTiling[l]));
                double ox = std::fmod(m_texWorldOriginX, t); if (ox < 0.0) ox += t;
                double oz = std::fmod(m_texWorldOriginZ, t); if (oz < 0.0) oz += t;
                ubo.texOffsetX[l] = static_cast<float>(ox);
                ubo.texOffsetZ[l] = static_cast<float>(oz);
            }
            // EAU.6 — sable sec / mouillé des côtes maritimes (0 = rendu inchangé).
            ubo.coastParams[0] = m_coastSeaLevelY;
            ubo.coastParams[1] = m_coastHasSea ? 1.0f : 0.0f;
            ubo.coastParams[2] = m_coastRunUpM;
            ubo.coastParams[3] = 0.0f;

            void* mapped = nullptr;
            if (vkMapMemory(device, m_uboMemory, 0, sizeof(FrameUbo), 0, &mapped) == VK_SUCCESS)
            {
                std::memcpy(mapped, &ubo, sizeof(FrameUbo));
                vkUnmapMemory(device, m_uboMemory);
            }
        }

        // ── CPU LOD selection & frustum culling ───────────────────────────────────
        // Collect per-LOD draw lists: [(patchIndex, morphFactor, niveaux des voisins)]
        static_assert(kLodPatchQuads == static_cast<int>(kPatchQuads) && kLodLevelCount == static_cast<int>(kTerrainLodCount),
            "TerrainLodMorph.h : grille ou niveaux differents de TerrainMesh.h");
        struct DrawEntry { uint32_t patchIdx; float morphFactor; float edgeLod[4]; };
        std::vector<DrawEntry> drawLists[kTerrainLodCount];

        const float patchWorldSize = static_cast<float>(kPatchQuads) * m_vertStepWorld;
        // Seuils de LOD définis pour un pas de 1 m (zone historique 1025² sur 1 km) :
        // mis à l'échelle du pas réel pour garder la densité de sommets à l'écran.
        const float lodScale = std::max(1.0f, m_vertStepWorld);

        // Diagnostic one-shot : trace patches retenus / rejetes au premier appel
        // Record apres un Init. Utile pour comprendre pourquoi le terrain ne
        // s'affiche pas (cull frustum trop agressif, camera mal placee, etc.).
        static bool s_recordDiagOnce = true;
        uint32_t diagCulled = 0;
        uint32_t diagKept = 0;

        for (uint32_t i = 0; i < static_cast<uint32_t>(m_patches.size()); ++i)
        {
            const TerrainPatchInfo& p = m_patches[i];

            // AABB in world space
            const engine::math::Vec3 bMin{ p.originX,                  p.minY, p.originZ };
            const engine::math::Vec3 bMax{ p.originX + patchWorldSize,  p.maxY, p.originZ + patchWorldSize };

            // Distance from camera to patch centre (XZ only)
            const float dx   = p.centerX - cameraPos.x;
            const float dz   = p.centerZ - cameraPos.z;
            const float dist = std::sqrt(dx * dx + dz * dz);
            // Monde en cellules : au-delà de la distance d'affichage (brouillard), le
            // patch n'est pas dessiné (0 = illimité, comportement historique).
            if (m_maxDrawDistance > 0.0f && dist - patchWorldSize > m_maxDrawDistance) { ++diagCulled; continue; }

            if (m_frustumCullEnabled && !frustum.TestAABB(bMin, bMax)) { ++diagCulled; continue; }
            ++diagKept;

            // Niveau effectif = niveau dessiné + fondu vers le suivant (seuils proportionnels au
            // pas de la heightmap, cf. kLodDistances). RND-08 (23/12/2026) : celui des quatre
            // voisins est calculé de la même façon (fonction de la seule distance) pour que les
            // deux patches d'un bord partagé y dessinent la même hauteur (TerrainLodMorph.h).
            const float effective = TerrainEffectiveLod(dist, kLodDistances, lodScale);
            const uint32_t lod = std::min(static_cast<uint32_t>(effective), kTerrainLodCount - 1u);
            auto lodAt = [&](float ox, float oz) {
                return TerrainEffectiveLod(std::sqrt((dx + ox) * (dx + ox) + (dz + oz) * (dz + oz)), kLodDistances, lodScale);
            };
            DrawEntry entry{ i, effective - static_cast<float>(lod), {} };
            entry.edgeLod[0] = lodAt(-patchWorldSize, 0.0f);
            entry.edgeLod[1] = lodAt(patchWorldSize, 0.0f);
            entry.edgeLod[2] = lodAt(0.0f, -patchWorldSize);
            entry.edgeLod[3] = lodAt(0.0f, patchWorldSize);
            drawLists[lod].push_back(entry);
        }

        if (s_recordDiagOnce)
        {
            s_recordDiagOnce = false;
            LOG_INFO(Render,
                "[TerrainRenderer] Record diag: patches total={} kept={} culled={} cam=({:.1f},{:.1f},{:.1f}) noUserTex={}",
                static_cast<uint32_t>(m_patches.size()), diagKept, diagCulled,
                cameraPos.x, cameraPos.y, cameraPos.z,
                m_noUserTextures ? 1 : 0);

            // ── Diag etendu : matrice viewProj, plans frustum, projections test ─
            // Permet de diagnostiquer en aval (cf. PR #427) si le bug est dans
            // ComputeViewMatrix (transposee), PerspectiveVulkan (Z[0,1]) ou
            // Frustum::ExtractFromMatrix (convention OpenGL r3+r2 vs Vulkan r2).
            //
            // Methode : projeter manuellement quelques points de test via la
            // matrice viewProj fournie a Record() (column-major), et reporter
            // clip.{x,y,z,w}. Un point "devant la camera" doit avoir clip.w>0.

            const float* M = viewProjMat4; // column-major, M[col*4+row]
            auto projXYZW = [M](float x, float y, float z, float w,
                                float& cx, float& cy, float& cz, float& cw) {
                // result.row_i = sum_j M[col=j, row=i] * v.j = sum_j M[j*4+i] * v.j
                cx = M[0]*x + M[4]*y + M[8] *z + M[12]*w;
                cy = M[1]*x + M[5]*y + M[9] *z + M[13]*w;
                cz = M[2]*x + M[6]*y + M[10]*z + M[14]*w;
                cw = M[3]*x + M[7]*y + M[11]*z + M[15]*w;
            };

            // Log la matrice viewProj brute (lignes successives, ordre row-major
            // pour la lisibilite humaine).
            LOG_INFO(Render, "[TerrainRenderer] viewProj row0=({:.4f},{:.4f},{:.4f},{:.4f})",
                M[0], M[4], M[8],  M[12]);
            LOG_INFO(Render, "[TerrainRenderer] viewProj row1=({:.4f},{:.4f},{:.4f},{:.4f})",
                M[1], M[5], M[9],  M[13]);
            LOG_INFO(Render, "[TerrainRenderer] viewProj row2=({:.4f},{:.4f},{:.4f},{:.4f})",
                M[2], M[6], M[10], M[14]);
            LOG_INFO(Render, "[TerrainRenderer] viewProj row3=({:.4f},{:.4f},{:.4f},{:.4f})",
                M[3], M[7], M[11], M[15]);

            // Projection de la position camera elle-meme (devrait donner view~origin
            // donc clip~(0,0,0,?) en theorie ; w pres de zero).
            {
                float cx, cy, cz, cw;
                projXYZW(cameraPos.x, cameraPos.y, cameraPos.z, 1.0f, cx, cy, cz, cw);
                LOG_INFO(Render, "[TerrainRenderer] proj(cam)=({:.2f},{:.2f},{:.2f},{:.2f})",
                    cx, cy, cz, cw);
            }
            // Projection de cam + (0,0,+100) : si la camera "regarde +Z" alors
            // ce point a w>0 (visible). Si elle regarde -Z, w<0 (derriere).
            {
                float cx, cy, cz, cw;
                projXYZW(cameraPos.x, cameraPos.y, cameraPos.z + 100.0f, 1.0f, cx, cy, cz, cw);
                LOG_INFO(Render, "[TerrainRenderer] proj(cam+Z100)=({:.2f},{:.2f},{:.2f},{:.2f})",
                    cx, cy, cz, cw);
            }
            // Projection de cam + (0,0,-100) : symetrique.
            {
                float cx, cy, cz, cw;
                projXYZW(cameraPos.x, cameraPos.y, cameraPos.z - 100.0f, 1.0f, cx, cy, cz, cw);
                LOG_INFO(Render, "[TerrainRenderer] proj(cam-Z100)=({:.2f},{:.2f},{:.2f},{:.2f})",
                    cx, cy, cz, cw);
            }
            // Projection du centre du patch central (le plus probable d'etre visible).
            if (!m_patches.empty())
            {
                const TerrainPatchInfo& pc = m_patches[m_patches.size() / 2];
                const float cyMid = (pc.minY + pc.maxY) * 0.5f;
                float cx, cy, cz, cw;
                projXYZW(pc.centerX, cyMid, pc.centerZ, 1.0f, cx, cy, cz, cw);
                LOG_INFO(Render, "[TerrainRenderer] proj(centerPatch=({:.0f},{:.1f},{:.0f}))=({:.2f},{:.2f},{:.2f},{:.2f})",
                    pc.centerX, cyMid, pc.centerZ, cx, cy, cz, cw);

                // Test plan-par-plan sur ce patch : pour chaque plan i,
                // calculer dot(plane.n, max-or-min-corner) + plane.d et reporter
                // s'il est negatif (rejet).
                const engine::math::Vec3 bMin{ pc.originX,                     pc.minY, pc.originZ };
                const engine::math::Vec3 bMax{ pc.originX + patchWorldSize,    pc.maxY, pc.originZ + patchWorldSize };
                const char* planeNames[6] = { "Left", "Right", "Top", "Bottom", "Near", "Far" };
                for (int i = 0; i < 6; ++i)
                {
                    const engine::math::Plane& p = frustum.GetPlane(static_cast<engine::math::Frustum::PlaneIndex>(i));
                    const float px = p.nx >= 0.0f ? bMax.x : bMin.x;
                    const float py = p.ny >= 0.0f ? bMax.y : bMin.y;
                    const float pz = p.nz >= 0.0f ? bMax.z : bMin.z;
                    const float dist = p.nx * px + p.ny * py + p.nz * pz + p.d;
                    LOG_INFO(Render,
                        "[TerrainRenderer]   plane[{}]={} n=({:.4f},{:.4f},{:.4f}) d={:.2f} positiveCorner=({:.0f},{:.0f},{:.0f}) signedDist={:.2f} {}",
                        i, planeNames[i], p.nx, p.ny, p.nz, p.d, px, py, pz, dist,
                        dist < 0.0f ? "REJECT" : "pass");
                }
            }
        }

        // ── Create / retrieve framebuffer ─────────────────────────────────────────
        VkImageView views[5] = {
            registry.getImageView(idA),
            registry.getImageView(idB),
            registry.getImageView(idC),
            registry.getImageView(idVelocity),
            registry.getImageView(idDepth)
        };

        // Premier terrain de la frame : efface le GBuffer ; suivants : LOAD.
        const VkRenderPass activeRenderPass = m_clearAttachments ? m_renderPass : m_renderPassLoad;

        FramebufferKey fbKey{};
        fbKey.renderPass = activeRenderPass;
        for (int i = 0; i < 5; ++i) fbKey.views[i] = views[i];
        fbKey.width  = extent.width;
        fbKey.height = extent.height;

        VkFramebuffer framebuffer = VK_NULL_HANDLE;
        auto it = m_fbCache.find(fbKey);
        if (it != m_fbCache.end())
        {
            framebuffer = it->second;
        }
        else
        {
            VkFramebufferCreateInfo fbCI{};
            fbCI.sType           = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
            fbCI.renderPass      = activeRenderPass;
            fbCI.attachmentCount = 5;
            fbCI.pAttachments    = views;
            fbCI.width           = extent.width;
            fbCI.height          = extent.height;
            fbCI.layers          = 1;

            if (vkCreateFramebuffer(device, &fbCI, nullptr, &framebuffer) != VK_SUCCESS ||
                framebuffer == VK_NULL_HANDLE)
            {
                LOG_ERROR(Render, "[TerrainRenderer] vkCreateFramebuffer failed");
                return;
            }
            m_fbCache[fbKey] = framebuffer;
        }

        // ── Begin render pass ─────────────────────────────────────────────────────
        VkClearValue clearValues[5]{};
        clearValues[0].color        = {{ 0.0f, 0.0f, 0.0f, 0.0f }};
        clearValues[1].color        = {{ 0.5f, 0.5f, 1.0f, 0.0f }};
        clearValues[2].color        = {{ 1.0f, 0.8f, 0.0f, 0.0f }};
        clearValues[3].color        = {{ 0.0f, 0.0f, 0.0f, 0.0f }};
        clearValues[4].depthStencil = { 1.0f, 0 };

        VkRenderPassBeginInfo rpBI{};
        rpBI.sType             = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        rpBI.renderPass        = activeRenderPass;
        rpBI.framebuffer       = framebuffer;
        rpBI.renderArea.offset = { 0, 0 };
        rpBI.renderArea.extent = extent;
        rpBI.clearValueCount   = 5;
        rpBI.pClearValues      = clearValues;

        vkCmdBeginRenderPass(cmd, &rpBI, VK_SUBPASS_CONTENTS_INLINE);

        // ── Set dynamic viewport / scissor ────────────────────────────────────────
        VkViewport vp{};
        vp.x        = 0.0f;
        vp.y        = 0.0f;
        vp.width    = static_cast<float>(extent.width);
        vp.height   = static_cast<float>(extent.height);
        vp.minDepth = 0.0f;
        vp.maxDepth = 1.0f;
        vkCmdSetViewport(cmd, 0, 1, &vp);

        VkRect2D scissor{};
        scissor.offset = { 0, 0 };
        scissor.extent = extent;
        vkCmdSetScissor(cmd, 0, 1, &scissor);

        // ── Bind pipeline & descriptor set ───────────────────────────────────────
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipeline);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                m_pipelineLayout, 0, 1, &m_descSet, 0, nullptr);

        // ── Bind shared vertex buffer ─────────────────────────────────────────────
        VkDeviceSize vbOffset = 0;
        vkCmdBindVertexBuffers(cmd, 0, 1, &m_meshGpu.vertexBuffer, &vbOffset);

        // ── Draw patches, grouped by LOD to minimise index buffer rebinds ─────────
        for (uint32_t lod = 0; lod < kTerrainLodCount; ++lod)
        {
            if (drawLists[lod].empty()) continue;

            // Bind index buffer for this LOD
            vkCmdBindIndexBuffer(cmd, m_meshGpu.lod[lod].buffer, 0, VK_INDEX_TYPE_UINT16);

            const uint32_t indexCount = m_meshGpu.lod[lod].indexCount;

            for (const DrawEntry& entry : drawLists[lod])
            {
                const TerrainPatchInfo& p = m_patches[entry.patchIdx];

                PushConstants pc{};
                pc.patchOriginX   = p.originX;
                pc.patchOriginZ   = p.originZ;
                pc.morphFactor    = entry.morphFactor;
                pc.lodLevel       = static_cast<int32_t>(lod);
                pc.noUserTextures = m_noUserTextures ? 1 : 0;
                std::memcpy(pc.edgeLod, entry.edgeLod, sizeof(pc.edgeLod));

                vkCmdPushConstants(cmd, m_pipelineLayout,
                                   VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
                                   0, sizeof(PushConstants), &pc);

                vkCmdDrawIndexed(cmd, indexCount, 1, 0, 0, 0);
            }
        }

        // ── M34.3: Draw cliff meshes (same render pass, separate pipeline) ─────────
        if (m_cliffPipeline != VK_NULL_HANDLE && !m_cliffMeshes.empty())
        {
            // Update cliff UBO (viewProj + prevViewProj)
            {
                CliffFrameUbo cliffUbo{};
                std::memcpy(cliffUbo.viewProj,     viewProjMat4,     sizeof(cliffUbo.viewProj));
                std::memcpy(cliffUbo.prevViewProj, prevViewProjMat4, sizeof(cliffUbo.prevViewProj));

                void* mapped = nullptr;
                if (vkMapMemory(device, m_cliffUboMemory, 0, sizeof(CliffFrameUbo), 0, &mapped) == VK_SUCCESS)
                {
                    std::memcpy(mapped, &cliffUbo, sizeof(CliffFrameUbo));
                    vkUnmapMemory(device, m_cliffUboMemory);
                }
            }

            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_cliffPipeline);
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                    m_cliffPipelineLayout, 0, 1, &m_cliffDescSet, 0, nullptr);

            // Viewport/scissor already set from terrain pass above

            for (const CliffMeshGpu& cliff : m_cliffMeshes)
            {
                if (cliff.vertexBuffer == VK_NULL_HANDLE || cliff.indexBuffer == VK_NULL_HANDLE)
                    continue;

                VkDeviceSize cliffVbOffset = 0;
                vkCmdBindVertexBuffers(cmd, 0, 1, &cliff.vertexBuffer, &cliffVbOffset);
                vkCmdBindIndexBuffer(cmd, cliff.indexBuffer, 0, VK_INDEX_TYPE_UINT16);
                vkCmdDrawIndexed(cmd, cliff.indexCount, 1, 0, 0, 0);
            }
        }

        vkCmdEndRenderPass(cmd);
    }

} // namespace engine::render::terrain
