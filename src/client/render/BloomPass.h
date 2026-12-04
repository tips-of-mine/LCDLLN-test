#pragma once

#include "src/client/render/FrameGraph.h"

#include <vulkan/vulkan_core.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <unordered_map>
#include <vector>

namespace engine::render
{
	/// Audit 2026-06-10 (Lot B2) — cache framebuffer (pattern WaterPass) :
	/// l'ancien framebuffer temporaire était détruit avant le vkQueueSubmit (UB).
	/// Clé partagée par les 4 sous-passes bloom (chaque sous-passe a SA map :
	/// la vue de sortie + l'extent suffisent à différencier les cibles/mips).
	struct BloomFramebufferKey
	{
		VkImageView outputView = VK_NULL_HANDLE;
		uint32_t width = 0;
		uint32_t height = 0;
		bool operator==(const BloomFramebufferKey& o) const noexcept
		{
			return outputView == o.outputView && width == o.width && height == o.height;
		}
	};
	struct BloomFramebufferKeyHash
	{
		size_t operator()(const BloomFramebufferKey& k) const noexcept
		{
			const size_t hView = std::hash<uintptr_t>{}(reinterpret_cast<uintptr_t>(k.outputView));
			const size_t hW = std::hash<uint32_t>{}(k.width);
			const size_t hH = std::hash<uint32_t>{}(k.height);
			return hView ^ (hW + 0x9e3779b9u) ^ (hH + 0x85ebca6bu);
		}
	};

	/// Bloom prefilter pass (M08.1): samples SceneColor_HDR, applies soft threshold (threshold + knee),
	/// writes BloomMip0 (HDR). Fullscreen triangle, one combined image sampler, push constants (threshold, knee).
	class BloomPrefilterPass
	{
	public:
		struct PrefilterParams
		{
			float threshold; ///< Luminance threshold (default 1.0).
			float knee;      ///< Soft transition (default 0.5).
		};

		BloomPrefilterPass() = default;
		BloomPrefilterPass(const BloomPrefilterPass&) = delete;
		BloomPrefilterPass& operator=(const BloomPrefilterPass&) = delete;

		/// Creates render pass, descriptor set layout, pool, sampler, pipeline.
		bool Init(VkDevice device, VkPhysicalDevice physicalDevice,
			VkFormat bloomFormat,
			const uint32_t* vertSpirv, size_t vertWordCount,
			const uint32_t* fragSpirv, size_t fragWordCount,
			uint32_t maxFrames = 2,
			VkPipelineCache pipelineCache = VK_NULL_HANDLE);

		/// Records prefilter: read idSceneColorHDR, write idBloomMip0. Extent = full resolution.
		void Record(VkDevice device, VkCommandBuffer cmd, Registry& registry,
			VkExtent2D extent,
			ResourceId idSceneColorHDR,
			ResourceId idBloomMip0,
			const PrefilterParams& params, uint32_t frameIndex);

		void Destroy(VkDevice device);

		/// Détruit les framebuffers cachés (appeler au resize avant FG destroy).
		void InvalidateFramebufferCache(VkDevice device);

		bool IsValid() const { return m_pipeline != VK_NULL_HANDLE; }

	private:
		/// Audit 2026-06-10 (Lot B2) — cache framebuffer (pattern WaterPass).
		std::unordered_map<BloomFramebufferKey, VkFramebuffer, BloomFramebufferKeyHash> m_framebufferCache;

		VkRenderPass          m_renderPass          = VK_NULL_HANDLE;
		VkDescriptorSetLayout  m_descriptorSetLayout = VK_NULL_HANDLE;
		VkDescriptorPool      m_descriptorPool      = VK_NULL_HANDLE;
		VkPipelineLayout     m_pipelineLayout      = VK_NULL_HANDLE;
		VkPipeline            m_pipeline            = VK_NULL_HANDLE;
		VkSampler             m_sampler             = VK_NULL_HANDLE;
		std::vector<VkDescriptorSet> m_descriptorSets;
		uint32_t m_maxFrames = 2;
	};

	/// Bloom downsample pass (M08.1): reads one mip, writes next (box 2x2). Fullscreen triangle.
	class BloomDownsamplePass
	{
	public:
		BloomDownsamplePass() = default;
		BloomDownsamplePass(const BloomDownsamplePass&) = delete;
		BloomDownsamplePass& operator=(const BloomDownsamplePass&) = delete;

		bool Init(VkDevice device, VkPhysicalDevice physicalDevice,
			VkFormat bloomFormat,
			const uint32_t* vertSpirv, size_t vertWordCount,
			const uint32_t* fragSpirv, size_t fragWordCount,
			uint32_t maxFrames = 2,
			VkPipelineCache pipelineCache = VK_NULL_HANDLE);

		/// Records downsample: read idSrc (larger mip), write idDst (smaller). extentDst = output size.
		/// mipIndex choisit un jeu de descripteurs propre à ce niveau (un par mip et par frame).
		void Record(VkDevice device, VkCommandBuffer cmd, Registry& registry,
			VkExtent2D extentDst,
			ResourceId idSrc,
			ResourceId idDst,
			uint32_t mipIndex,
			uint32_t frameIndex);

		void Destroy(VkDevice device);

		/// Détruit les framebuffers cachés (appeler au resize avant FG destroy).
		void InvalidateFramebufferCache(VkDevice device);

		bool IsValid() const { return m_pipeline != VK_NULL_HANDLE; }

	private:
		/// Audit 2026-06-10 (Lot B2) — cache framebuffer (pattern WaterPass).
		std::unordered_map<BloomFramebufferKey, VkFramebuffer, BloomFramebufferKeyHash> m_framebufferCache;

		VkRenderPass          m_renderPass          = VK_NULL_HANDLE;
		VkDescriptorSetLayout  m_descriptorSetLayout = VK_NULL_HANDLE;
		VkDescriptorPool      m_descriptorPool      = VK_NULL_HANDLE;
		VkPipelineLayout     m_pipelineLayout      = VK_NULL_HANDLE;
		VkPipeline            m_pipeline            = VK_NULL_HANDLE;
		VkSampler             m_sampler             = VK_NULL_HANDLE;
		std::vector<VkDescriptorSet> m_descriptorSets;
		uint32_t m_maxFrames = 2;
	};

	/// Bloom upsample pass (M08.2): Up_i = mélange(Down_i, tente(Up_{i+1})), du plus petit mip vers Mip0.
	class BloomUpsamplePass
	{
	public:
		BloomUpsamplePass() = default;
		BloomUpsamplePass(const BloomUpsamplePass&) = delete;
		BloomUpsamplePass& operator=(const BloomUpsamplePass&) = delete;

		bool Init(VkDevice device, VkPhysicalDevice physicalDevice,
			VkFormat bloomFormat,
			const uint32_t* vertSpirv, size_t vertWordCount,
			const uint32_t* fragSpirv, size_t fragWordCount,
			uint32_t maxFrames = 2,
			VkPipelineCache pipelineCache = VK_NULL_HANDLE);

		/// Records upsample : idDst = mélange(idDown, tente(idSrc)). idSrc = mip plus petit,
		/// idDown = BloomDown du même niveau. Écriture complète (pas de LOAD ni de blend) :
		/// aucune accumulation d'une frame à l'autre. mipIndex : jeu de descripteurs du niveau.
		void Record(VkDevice device, VkCommandBuffer cmd, Registry& registry,
			VkExtent2D extentDst,
			ResourceId idSrc,
			ResourceId idDown,
			ResourceId idDst,
			uint32_t mipIndex,
			uint32_t frameIndex);

		void Destroy(VkDevice device);

		/// Détruit les framebuffers cachés (appeler au resize avant FG destroy).
		void InvalidateFramebufferCache(VkDevice device);

		bool IsValid() const { return m_pipeline != VK_NULL_HANDLE; }

	private:
		/// Audit 2026-06-10 (Lot B2) — cache framebuffer (pattern WaterPass).
		std::unordered_map<BloomFramebufferKey, VkFramebuffer, BloomFramebufferKeyHash> m_framebufferCache;

		VkRenderPass          m_renderPass          = VK_NULL_HANDLE;
		VkDescriptorSetLayout m_descriptorSetLayout = VK_NULL_HANDLE;
		VkDescriptorPool      m_descriptorPool      = VK_NULL_HANDLE;
		VkPipelineLayout      m_pipelineLayout      = VK_NULL_HANDLE;
		VkPipeline            m_pipeline            = VK_NULL_HANDLE;
		VkSampler             m_sampler             = VK_NULL_HANDLE;
		std::vector<VkDescriptorSet> m_descriptorSets;
		uint32_t m_maxFrames = 2;
	};

	/// Bloom combine pass (M08.2): SceneColor_HDR + bloom * intensity → HDR output (before tonemap).
	class BloomCombinePass
	{
	public:
		struct CombineParams
		{
			float intensity; ///< Bloom intensity multiplier (config: bloom.intensity).
		};

		BloomCombinePass() = default;
		BloomCombinePass(const BloomCombinePass&) = delete;
		BloomCombinePass& operator=(const BloomCombinePass&) = delete;

		bool Init(VkDevice device, VkPhysicalDevice physicalDevice,
			VkFormat hdrFormat,
			const uint32_t* vertSpirv, size_t vertWordCount,
			const uint32_t* fragSpirv, size_t fragWordCount,
			uint32_t maxFrames = 2,
			VkPipelineCache pipelineCache = VK_NULL_HANDLE);

		/// Records combine: read idSceneColorHDR and idBloom, write idSceneColorHDRWithBloom.
		void Record(VkDevice device, VkCommandBuffer cmd, Registry& registry,
			VkExtent2D extent,
			ResourceId idSceneColorHDR,
			ResourceId idBloom,
			ResourceId idSceneColorHDRWithBloom,
			const CombineParams& params, uint32_t frameIndex);

		void Destroy(VkDevice device);

		/// Détruit les framebuffers cachés (appeler au resize avant FG destroy).
		void InvalidateFramebufferCache(VkDevice device);

		bool IsValid() const { return m_pipeline != VK_NULL_HANDLE; }

	private:
		/// Audit 2026-06-10 (Lot B2) — cache framebuffer (pattern WaterPass).
		std::unordered_map<BloomFramebufferKey, VkFramebuffer, BloomFramebufferKeyHash> m_framebufferCache;

		VkRenderPass          m_renderPass          = VK_NULL_HANDLE;
		VkDescriptorSetLayout m_descriptorSetLayout = VK_NULL_HANDLE;
		VkDescriptorPool      m_descriptorPool      = VK_NULL_HANDLE;
		VkPipelineLayout      m_pipelineLayout      = VK_NULL_HANDLE;
		VkPipeline            m_pipeline            = VK_NULL_HANDLE;
		VkSampler             m_sampler             = VK_NULL_HANDLE;
		std::vector<VkDescriptorSet> m_descriptorSets;
		uint32_t m_maxFrames = 2;
	};
}
