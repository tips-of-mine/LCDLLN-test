#pragma once

// METEO.1 (31/12/2026) — dessin de la pluie, de la neige, du sable, des éclaboussures et des
// particules de combat, dans la passe « Water » (après l'eau, les décors transmissifs et les
// vortex). Shaders : game/data/shaders/weather_fx.vert / .frag.
//
// Deux cibles : la couleur de la scène (en LOAD) et « FxVelocity » (effacée à chaque image),
// lue par l'anticrénelage temporel. Record doit donc être appelé à CHAQUE image, même par beau
// temps : il ne coûte alors qu'un effacement.

#include "src/client/render/FrameGraph.h"
#include "src/client/render/ParticleSystem.h"
#include "src/client/render/WeatherShelter.h"

#include <vulkan/vulkan_core.h>

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace engine::render
{
	/// Miroir std140 de WeatherFxUbo (weather_fx.vert / .frag).
	struct WeatherFxUbo
	{
		float viewProj[16];
		float prevViewProj[16];
		float cameraPos[4];     ///< xyz ; w = durée de l'image (s)
		float cameraRight[4];   ///< xyz ; w = 1 / largeur (rempli par Record)
		float cameraUp[4];      ///< xyz ; w = 1 / hauteur (rempli par Record)
		float wind[4];          ///< xz = décalage cumulé (m) ; yw = vitesse (m/s)
		float fall[4];          ///< chute cumulée (m) : pluie, neige, sable ; w = temps (s)
		float light[4];         ///< rgb ; w = angle d'un pixel (rad)
		float shelterOrigin[4]; ///< rempli par Record
		float amounts[4];       ///< pluie, neige, sable, éclaboussures [0, 1]
	};
	static_assert(sizeof(WeatherFxUbo) == 256, "WeatherFxUbo : 256 octets (weather_fx.vert)");

	/// Nombre de gouttes, flocons, grains et éclaboussures à pleine intensité, avant le
	/// facteur de qualité (render.weather.density).
	struct WeatherFxCounts
	{
		uint32_t rain = 24000;
		uint32_t snow = 20000;
		uint32_t sand = 9000;
		uint32_t splash = 1400;
	};

	class WeatherFxPass final
	{
	public:
		static constexpr VkFormat kVelocityFormat = VK_FORMAT_R16G16B16A16_SFLOAT;

		WeatherFxPass() = default;
		WeatherFxPass(const WeatherFxPass&) = delete;
		WeatherFxPass& operator=(const WeatherFxPass&) = delete;

		/// Crée render pass, descripteurs, tampons (un jeu par image en vol) et pipeline.
		/// \return false si un objet Vulkan n'a pas pu être créé (la passe reste invalide).
		bool Init(VkDevice device, VkPhysicalDevice physicalDevice, VkFormat sceneColorHDRFormat,
			const uint32_t* vertSpirv, size_t vertWordCount,
			const uint32_t* fragSpirv, size_t fragWordCount,
			uint32_t maxFrames = 2, VkPipelineCache pipelineCache = VK_NULL_HANDLE);

		void Destroy(VkDevice device);

		/// À appeler au redimensionnement, avant la destruction des images du frame graph.
		void InvalidateFramebufferCache(VkDevice device);

		bool IsValid() const { return m_pipeline != VK_NULL_HANDLE; }

		/// Efface FxVelocity puis dessine. \param ubo paramètres de l'image ; \param counts
		/// instances à pleine intensité, déjà multipliées par la densité ; \param particles
		/// triées de la plus lointaine à la plus proche. Effet de bord : écrit les tampons de
		/// \p frameIndex. Thread de rendu.
		void Record(VkDevice device, VkCommandBuffer cmd, Registry& registry, VkExtent2D extent,
			ResourceId idSceneDepth, ResourceId idSceneColorOut, ResourceId idFxVelocity,
			WeatherFxUbo ubo, const WeatherFxCounts& counts, const WeatherShelter& shelter,
			const std::vector<ParticleInstanceGpu>& particles, uint32_t frameIndex);

	private:
		struct MappedBuffer
		{
			VkBuffer buffer = VK_NULL_HANDLE;
			VkDeviceMemory memory = VK_NULL_HANDLE;
			void* mapped = nullptr;
		};
		struct FrameData
		{
			MappedBuffer ubo, shelter, particles;
			VkDescriptorSet set = VK_NULL_HANDLE;
		};
		struct FramebufferKey
		{
			VkImageView color = VK_NULL_HANDLE, velocity = VK_NULL_HANDLE;
			uint32_t width = 0, height = 0;
			bool operator==(const FramebufferKey&) const = default;
		};
		struct FramebufferKeyHash
		{
			size_t operator()(const FramebufferKey& k) const
			{
				const auto h = [](auto v) { return std::hash<uint64_t>{}((uint64_t)(v)); };
				return h(k.color) ^ (h(k.velocity) * 31u) ^ (static_cast<size_t>(k.width) << 16) ^ k.height;
			}
		};

		bool CreateMapped(VkDevice device, VkPhysicalDevice physicalDevice, VkDeviceSize size, VkBufferUsageFlags usage, MappedBuffer& out);
		static void DestroyMapped(VkDevice device, MappedBuffer& b);

		VkRenderPass m_renderPass = VK_NULL_HANDLE;
		VkDescriptorSetLayout m_setLayout = VK_NULL_HANDLE;
		VkDescriptorPool m_descriptorPool = VK_NULL_HANDLE;
		VkPipelineLayout m_pipelineLayout = VK_NULL_HANDLE;
		VkPipeline m_pipeline = VK_NULL_HANDLE;
		VkSampler m_depthSampler = VK_NULL_HANDLE;
		std::vector<FrameData> m_frames;
		std::unordered_map<FramebufferKey, VkFramebuffer, FramebufferKeyHash> m_framebufferCache;
	};
}
