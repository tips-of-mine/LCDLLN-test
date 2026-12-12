#pragma once

// Rendu naturel (12/12/2026) — reflets en espace écran (SSR) et sols mouillés.
//
// Les surfaces lisses (métal, dalles polies, cristaux) et les sols mouillés par la pluie
// reflètent le décor visible à l'écran au lieu du seul ciel. Passe plein écran dessinée
// dans la passe « Water » (cible SceneColor_HDR_PostWater, en LOAD), juste après la copie
// de la scène éclairée et avant l'eau, avec un mélange additif signé : le shader écrit la
// correction à apporter (reflet réel − reflet de ciel déjà ajouté par l'éclairage).
// Shaders : game/data/shaders/ssr.vert / ssr.frag. Réglages : render.ssr.* (config.json).
// Documentation : docs/rendu/RENDU_NATUREL.md.

#include "src/client/render/FrameGraph.h"

#include <vulkan/vulkan_core.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <unordered_map>
#include <vector>

namespace engine::render
{
	/// Push constants de ssr.vert / ssr.frag (112 o, sous la limite garantie de 128 o).
	struct SsrPushConstants
	{
		float viewProj[16]; ///< offset  0 : vue-projection caméra (colonne-major, repère de rendu).
		float cameraPos[4]; ///< offset 64 : xyz = caméra ; w = portée maximale des rayons (m).
		float params[4];    ///< offset 80 : x = intensité, y = sol mouillé [0,1], z = rugosité limite, w = indice de frame.
		float screen[4];    ///< offset 96 : xy = 1 / taille écran, zw = taille écran.
	};
	static_assert(sizeof(SsrPushConstants) == 112, "SsrPushConstants doit faire 112 octets");

	/// Images d'entrée de la passe (vues du FrameGraph et ressources IBL du pipeline).
	struct SsrInputs
	{
		ResourceId sceneColor = kInvalidResourceId; ///< SceneColor_HDR (SHADER_READ_ONLY_OPTIMAL)
		ResourceId depth      = kInvalidResourceId; ///< profondeur de la scène
		ResourceId gbufferA   = kInvalidResourceId; ///< albédo
		ResourceId gbufferB   = kInvalidResourceId; ///< normale (+ classe de surface)
		ResourceId gbufferC   = kInvalidResourceId; ///< ORM
		ResourceId output     = kInvalidResourceId; ///< SceneColor_HDR_PostWater (COLOR_ATTACHMENT_OPTIMAL)
		VkImageView prefilterView    = VK_NULL_HANDLE; ///< cubemap spéculaire préfiltrée (IBL)
		VkSampler   prefilterSampler = VK_NULL_HANDLE;
		VkImageView brdfLutView      = VK_NULL_HANDLE; ///< LUT BRDF (split-sum)
		VkSampler   brdfLutSampler   = VK_NULL_HANDLE;
	};

	class ScreenSpaceReflectionPass final
	{
	public:
		ScreenSpaceReflectionPass() = default;
		ScreenSpaceReflectionPass(const ScreenSpaceReflectionPass&) = delete;
		ScreenSpaceReflectionPass& operator=(const ScreenSpaceReflectionPass&) = delete;

		/// Crée render pass (1 attachement couleur en LOAD), layout de descripteurs (7 images,
		/// un jeu par frame), samplers et pipeline (triangle plein écran, mélange additif).
		/// \param maxFrames  Frames en vol (un jeu de descripteurs par frame).
		/// \return false si un objet Vulkan n'a pas pu être créé (la passe reste invalide).
		bool Init(VkDevice device, VkFormat sceneColorHDRFormat,
			const uint32_t* vertSpirv, size_t vertWordCount,
			const uint32_t* fragSpirv, size_t fragWordCount,
			uint32_t maxFrames = 2,
			VkPipelineCache pipelineCache = VK_NULL_HANDLE);

		/// Ajoute les reflets à \p in.output. Aucun effet si la passe est invalide, si une
		/// image manque ou si l'IBL n'est pas prêt (pas de reflet de ciel à remplacer).
		/// \param pc  Push constants remplies par l'appelant (screen est complété ici).
		void Record(VkDevice device, VkCommandBuffer cmd, Registry& registry, VkExtent2D extent,
			const SsrInputs& in, SsrPushConstants pc, uint32_t frameIndex);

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

		VkRenderPass          m_renderPass     = VK_NULL_HANDLE;
		VkDescriptorSetLayout m_setLayout      = VK_NULL_HANDLE;
		VkDescriptorPool      m_descriptorPool = VK_NULL_HANDLE;
		VkPipelineLayout      m_pipelineLayout = VK_NULL_HANDLE;
		VkPipeline            m_pipeline       = VK_NULL_HANDLE;
		VkSampler             m_linearSampler  = VK_NULL_HANDLE;
		VkSampler             m_nearestSampler = VK_NULL_HANDLE;
		std::vector<VkDescriptorSet> m_sets;
		uint32_t              m_maxFrames      = 0;
		std::unordered_map<FramebufferKey, VkFramebuffer, FramebufferKeyHash> m_framebufferCache;
	};
}
