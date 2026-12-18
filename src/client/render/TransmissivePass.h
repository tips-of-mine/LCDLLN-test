#pragma once

// Matériaux transmissifs (05/12/2026) — décors translucides à travers lesquels on voit
// la scène, déformée et teintée (cristaux de l'Oracle d'abord ; donjons, grottes et autres
// décors ensuite). Générique : un matériau glTF qui porte KHR_materials_transmission
// (transmissionFactor > 0) est retiré du GBuffer et dessiné ici, après l'éclairage, dans
// la passe « Water » (cible SceneColor_HDR_PostWater, source SceneColor_HDR + profondeur).
// Shaders : game/data/shaders/transmissive.vert / transmissive.frag.

#include "src/client/render/AssetRegistry.h"
#include "src/client/render/FrameGraph.h"
#include "src/client/render/InstanceBatch.h"

#include <vulkan/vulkan_core.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <unordered_map>
#include <vector>

namespace engine::render
{
	/// Push constants de transmissive.vert / .frag (128 o, std430 des push_constant).
	struct TransmissivePushConstants
	{
		float viewProj[16];  ///< offset   0 : matrice vue-projection (repère de rendu).
		float cameraPos[4];  ///< offset  64 : xyz = caméra ; w = force de la déformation (UV écran).
		float sunDir[4];     ///< offset  80 : xyz = direction VERS le soleil ; w = ambiance (luminance).
		float sunColor[4];   ///< offset  96 : rgb = radiance du soleil ; w = temps (s, rides de l'eau calme).
		float screen[4];     ///< offset 112 : xy = 1 / taille écran ; z = indice de matériau ; w = libre.
	};
	static_assert(sizeof(TransmissivePushConstants) == 128, "TransmissivePushConstants doit faire 128 octets");

	class TransmissivePass final
	{
	public:
		TransmissivePass() = default;
		TransmissivePass(const TransmissivePass&) = delete;
		TransmissivePass& operator=(const TransmissivePass&) = delete;

		/// Crée render pass (1 attachement couleur en LOAD), layout de descripteurs (set 1 :
		/// couleur + profondeur de la scène), samplers et pipeline (set 0 = matériaux bindless).
		/// \param materialSetLayout  Layout du MaterialDescriptorCache (VK_NULL_HANDLE → échec).
		bool Init(VkDevice device, VkFormat sceneColorHDRFormat,
			const uint32_t* vertSpirv, size_t vertWordCount,
			const uint32_t* fragSpirv, size_t fragWordCount,
			VkDescriptorSetLayout materialSetLayout,
			uint32_t maxFrames = 2,
			VkPipelineCache pipelineCache = VK_NULL_HANDLE);

		/// Dessine \p batchCount lots par-dessus \p idSceneColorOut (en COLOR_ATTACHMENT_OPTIMAL),
		/// en lisant \p idSceneColorIn et \p idSceneDepth (SHADER_READ_ONLY_OPTIMAL).
		/// Aucun effet si la passe est invalide ou s'il n'y a rien à dessiner.
		void Record(VkDevice device, VkCommandBuffer cmd, Registry& registry, VkExtent2D extent,
			ResourceId idSceneColorIn, ResourceId idSceneDepth, ResourceId idSceneColorOut,
			const TransmissivePushConstants& paramsBase,
			const InstanceBatch* batches, uint32_t batchCount, VkBuffer instanceBuffer,
			uint32_t frameIndex);

		void Destroy(VkDevice device);
		/// Détruit les framebuffers cachés (au resize, avant la destruction du FrameGraph).
		void InvalidateFramebufferCache(VkDevice device);
		bool IsValid() const { return m_pipeline != VK_NULL_HANDLE; }

	private:
		struct FramebufferKey
		{
			VkImageView outputView = VK_NULL_HANDLE;
			uint32_t width = 0;
			uint32_t height = 0;
			bool operator==(const FramebufferKey& o) const noexcept
			{
				return outputView == o.outputView && width == o.width && height == o.height;
			}
		};
		struct FramebufferKeyHash
		{
			size_t operator()(const FramebufferKey& k) const noexcept
			{
				return std::hash<uintptr_t>{}(reinterpret_cast<uintptr_t>(k.outputView))
					^ (std::hash<uint32_t>{}(k.width) + 0x9e3779b9u) ^ (std::hash<uint32_t>{}(k.height) + 0x85ebca6bu);
			}
		};

		VkRenderPass          m_renderPass          = VK_NULL_HANDLE;
		VkDescriptorSetLayout m_sceneSetLayout      = VK_NULL_HANDLE;
		VkDescriptorPool      m_descriptorPool      = VK_NULL_HANDLE;
		VkPipelineLayout      m_pipelineLayout      = VK_NULL_HANDLE;
		VkPipeline            m_pipeline            = VK_NULL_HANDLE;
		VkSampler             m_sceneColorSampler   = VK_NULL_HANDLE;
		VkSampler             m_sceneDepthSampler   = VK_NULL_HANDLE;
		std::vector<VkDescriptorSet> m_sceneSets;
		uint32_t              m_maxFrames           = 0;
		std::unordered_map<FramebufferKey, VkFramebuffer, FramebufferKeyHash> m_framebufferCache;
	};
}
