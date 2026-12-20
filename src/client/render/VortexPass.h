#pragma once

// Vortex de portail (06/12/2026) — repère visuel, compréhensible par tous les joueurs, d'une
// entrée de quête ou de raid ; le même objet marque, à l'intérieur, la sortie d'une quête non
// terminée. Disque vertical qui tourne devant la porte (spirale, cœur lumineux, étincelles,
// scène derrière aspirée en tourbillon) ; la lueur au sol n'est plus dessinée (09/12/2026). Couleur selon le type (bleu quête,
// violet raid, vert voyage entre cartes depuis la v1.0.149) ; terne et lent quand le joueur ne remplit pas les conditions, vif sinon.
// Dessiné dans la passe « Water » (cible SceneColor_HDR_PostWater, source SceneColor_HDR +
// profondeur), après l'eau et les décors transmissifs. Données : world.vortices du zone.json
// de chaque cellule (tools/world_gen, VortexDef). Shaders : game/data/shaders/vortex.vert/.frag.

#include "src/client/render/FrameGraph.h"

#include <vulkan/vulkan_core.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <unordered_map>
#include <vector>

namespace engine::render
{
	/// Un vortex à dessiner pour la frame (repère de rendu), copié dans le RenderState.
	struct VortexDraw
	{
		float center[3] = { 0.0f, 0.0f, 0.0f }; ///< centre du disque (m)
		float radius    = 2.5f;                 ///< rayon du disque (m)
		float right[3]  = { 1.0f, 0.0f, 0.0f }; ///< axe horizontal du disque (unitaire)
		float groundY   = 0.0f;                 ///< altitude du sol sous le vortex (m)
		float color[3]  = { 0.35f, 0.65f, 1.0f }; ///< couleur du type (quête, raid)
		float glow      = 1.0f;                 ///< éclat [0 terne, 1 vif] ; fumée : densité maximale
		/// Playtest du 17/12/2026 — 0 = vortex (disque), 2 = colonne de fumée (vortex.frag) :
		/// center = pied de la colonne, radius = demi-largeur (m), right = axe droit de la caméra
		/// (horizontal), height = hauteur de la colonne (m), color = teinte de la fumée.
		/// Playtest ORA-40 (18/12/2026) — 3 = flamme (mêmes champs que la fumée ; color = teinte de la pointe).
		/// Playtest FX-02 (20/12/2026 soir) — 4 = halo de soin (mêmes champs ; color = teinte du halo,
		/// glow = intensité).
		uint8_t mode    = 0;
		float height    = 0.0f;                 ///< fumée : hauteur de la colonne (m)
		float timeOffset = 0.0f;                ///< décalage de l'animation (s) : couches distinctes
	};

	/// Push constants de vortex.vert / .frag (128 o, std430 des push_constant).
	struct VortexPushConstants
	{
		float viewProj[16]; ///< offset   0 : matrice vue-projection (repère de rendu).
		float center[4];    ///< offset  64 : xyz = centre du disque ; w = rayon (m).
		float right[4];     ///< offset  80 : xyz = axe horizontal du disque ; w = temps (s).
		float color[4];     ///< offset  96 : rgb = couleur du type ; w = éclat [0, 1].
		float params[4];    ///< offset 112 : xy = 1 / taille écran ; z = mode (0 disque, 1 sol) ; w = sol (m).
	};
	static_assert(sizeof(VortexPushConstants) == 128, "VortexPushConstants doit faire 128 octets");

	class VortexPass final
	{
	public:
		VortexPass() = default;
		VortexPass(const VortexPass&) = delete;
		VortexPass& operator=(const VortexPass&) = delete;

		/// Crée render pass (1 attachement couleur en LOAD), layout de descripteurs (set 0 :
		/// couleur + profondeur de la scène, un jeu par frame), samplers et pipeline (quad
		/// généré dans le shader, mélange prémultiplié, sans test de profondeur matériel).
		/// \param maxFrames  Frames en vol (un jeu de descripteurs par frame).
		/// \return false si un objet Vulkan n'a pas pu être créé (la passe reste invalide).
		bool Init(VkDevice device, VkFormat sceneColorHDRFormat,
			const uint32_t* vertSpirv, size_t vertWordCount,
			const uint32_t* fragSpirv, size_t fragWordCount,
			uint32_t maxFrames = 2,
			VkPipelineCache pipelineCache = VK_NULL_HANDLE);

		/// Dessine \p drawCount vortex (disque seul ; 09/12/2026 : plus de lueur au sol) par-dessus \p idSceneColorOut
		/// (COLOR_ATTACHMENT_OPTIMAL), en lisant \p idSceneColorIn et \p idSceneDepth
		/// (SHADER_READ_ONLY_OPTIMAL). Aucun effet si la passe est invalide ou sans vortex.
		/// \param viewProj     Matrice vue-projection (16 floats, column-major).
		/// \param timeSeconds  Horloge de l'animation (s).
		void Record(VkDevice device, VkCommandBuffer cmd, Registry& registry, VkExtent2D extent,
			ResourceId idSceneColorIn, ResourceId idSceneDepth, ResourceId idSceneColorOut,
			const float* viewProj, float timeSeconds,
			const VortexDraw* draws, uint32_t drawCount, uint32_t frameIndex);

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

		VkRenderPass          m_renderPass        = VK_NULL_HANDLE;
		VkDescriptorSetLayout m_sceneSetLayout    = VK_NULL_HANDLE;
		VkDescriptorPool      m_descriptorPool    = VK_NULL_HANDLE;
		VkPipelineLayout      m_pipelineLayout    = VK_NULL_HANDLE;
		VkPipeline            m_pipeline          = VK_NULL_HANDLE;
		VkSampler             m_sceneColorSampler = VK_NULL_HANDLE;
		VkSampler             m_sceneDepthSampler = VK_NULL_HANDLE;
		std::vector<VkDescriptorSet> m_sceneSets;
		uint32_t              m_maxFrames         = 0;
		std::unordered_map<FramebufferKey, VkFramebuffer, FramebufferKeyHash> m_framebufferCache;
	};

	/// Couleur d'un type de vortex (0 = quête : bleu, 1 = raid : violet, 2 = voyage entre cartes :
	/// vert des flammes de l'arche, v1.0.149), rgb linéaire [0, 1].
	void VortexKindColor(uint8_t kind, float outRgb[3]);
}
