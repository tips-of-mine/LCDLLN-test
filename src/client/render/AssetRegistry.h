#pragma once

#include "src/shared/core/Config.h"
#include "src/shared/math/Math.h"

#include <vulkan/vulkan_core.h>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace engine::render
{
	/// Stable asset identifier (0 = invalid). Used for cache lookup and handle validity.
	using AssetId = uint32_t;
	constexpr AssetId kInvalidAssetId = 0;

	/// Maximum LOD levels in the chain (M09.3).
	constexpr uint32_t kMeshLodLevelCount = 4;

	/// GPU mesh data: vertex and index buffers (owned by registry). Allocations store
	/// VkDeviceMemory as opaque void* for compatibility with older VMA-based code.
	/// M09.3: optional LOD chain — when lodLevelCount > 0, each LOD has indexOffset/indexCount in the same index buffer.
	struct MeshAsset
	{
		VkBuffer vertexBuffer = VK_NULL_HANDLE;
		VkBuffer indexBuffer = VK_NULL_HANDLE;
		void* vertexAlloc = nullptr; ///< VkDeviceMemory
		void* indexAlloc = nullptr; ///< VkDeviceMemory
		uint32_t vertexCount = 0;
		uint32_t indexCount = 0;

		/// M09.3: LOD chain. 0 = single LOD (use indexCount for LOD0). 1..kMeshLodLevelCount = number of LODs.
		uint32_t lodLevelCount = 0;
		uint32_t lodIndexOffset[kMeshLodLevelCount] = { 0, 0, 0, 0 };
		uint32_t lodIndexCount[kMeshLodLevelCount] = { 0, 0, 0, 0 };
		engine::math::Vec3 localBoundsMin{ 0.0f, 0.0f, 0.0f };
		engine::math::Vec3 localBoundsMax{ 0.0f, 0.0f, 0.0f };
		bool hasLocalBounds = false;

		/// Returns index count for the given LOD level (0..3). When lodLevelCount==0, returns indexCount for LOD0 only.
		uint32_t GetLodIndexCount(uint32_t lodLevel) const
		{
			if (lodLevelCount == 0)
				return (lodLevel == 0) ? indexCount : 0;
			if (lodLevel >= kMeshLodLevelCount) return 0;
			return lodIndexCount[lodLevel];
		}
		/// Returns index buffer offset (in indices) for the given LOD level. When lodLevelCount==0, returns 0 for LOD0.
		uint32_t GetLodIndexOffset(uint32_t lodLevel) const
		{
			if (lodLevelCount == 0)
				return (lodLevel == 0) ? 0u : 0u;
			if (lodLevel >= kMeshLodLevelCount) return 0;
			return lodIndexOffset[lodLevel];
		}
	};

	/// GPU texture data: image and view (owned by registry). Allocation stores
	/// VkDeviceMemory as opaque void* for compatibility with older VMA-based code.
	struct TextureAsset
	{
		VkImage image = VK_NULL_HANDLE;
		VkImageView view = VK_NULL_HANDLE;
		void* allocation = nullptr; ///< VkDeviceMemory
		uint32_t width = 0;
		uint32_t height = 0;
	};

	/// Stable handle to a mesh asset. Invalid after registry destroy or if load failed.
	class MeshHandle
	{
	public:
		MeshHandle() = default;
		MeshHandle(class AssetRegistry* registry, AssetId id) : m_registry(registry), m_id(id) {}

		/// Returns true if the handle refers to a loaded mesh.
		bool IsValid() const;
		/// Returns the mesh asset, or nullptr if invalid.
		MeshAsset* Get() const;
		AssetId Id() const { return m_id; }

	private:
		class AssetRegistry* m_registry = nullptr;
		AssetId m_id = kInvalidAssetId;
	};

	/// Stable handle to a texture asset. Invalid after registry destroy or if load failed.
	class TextureHandle
	{
	public:
		TextureHandle() = default;
		TextureHandle(class AssetRegistry* registry, AssetId id) : m_registry(registry), m_id(id) {}

		/// Returns true if the handle refers to a loaded texture.
		bool IsValid() const;
		/// Returns the texture asset, or nullptr if invalid.
		TextureAsset* Get() const;
		AssetId Id() const { return m_id; }

	private:
		class AssetRegistry* m_registry = nullptr;
		AssetId m_id = kInvalidAssetId;
	};

	/// Asset registry: cache by path, load mesh/texture from content path, ownership explicit (destroy on shutdown).
	/// Paths are relative to config paths.content (e.g. "meshes/test.mesh", "textures/test.texr").
	class AssetRegistry
	{
	public:
		AssetRegistry() = default;
		AssetRegistry(const AssetRegistry&) = delete;
		AssetRegistry& operator=(const AssetRegistry&) = delete;

		/// Initializes the registry for loading. vmaAllocator = centralised GPU allocator (VMA); cast to VmaAllocator in impl.
		void Init(VkDevice device, VkPhysicalDevice physicalDevice, void* vmaAllocator, const engine::core::Config& config);

		/// Fournit la queue + famille servant aux uploads device-local (staging). Si
		/// renseignée, CreateMeshFromData crée des buffers DEVICE_LOCAL (rapides en
		/// rendu) via une copie de staging au lieu de buffers HOST_VISIBLE (lents,
		/// lus par le GPU via PCIe à chaque frame). À appeler une fois après Init.
		void SetUploadContext(VkQueue uploadQueue, uint32_t uploadQueueFamilyIndex)
		{
			m_uploadQueue = uploadQueue;
			m_uploadQueueFamily = uploadQueueFamilyIndex;
		}

		/// Loads a mesh from content path (relative to paths.content). Returns cached asset if already loaded.
		/// Format: minimal binary .mesh (see implementation). Returns invalid handle on failure.
		MeshHandle LoadMesh(std::string_view relativePath);

		/// Crée un MeshAsset GPU à partir de données en mémoire (props chargés depuis
		/// glTF, chantier B). Les sommets doivent être au format `kMeshVertexStride`
		/// (pos[3]+normal[3]+uv[2] = 32 octets), identique au format `.mesh`, pour être
		/// compatibles avec le pipeline GeometryPass. Pas de cache (chaque appel crée un
		/// nouvel asset, libéré au Shutdown du registry).
		/// \param vertexData    Pointeur vers `vertexCount * 32` octets (8 floats/sommet).
        /// \param vertexCount   Nombre de sommets.
        /// \param indices       Index buffer (uint32, triangle list).
        /// \param indexCount    Nombre d'indices.
		/// \return Handle invalide si device absent, données vides, ou échec Vulkan.
		MeshHandle CreateMeshFromData(const void* vertexData, uint32_t vertexCount,
		                              const uint32_t* indices, uint32_t indexCount);

		/// Loads a texture from content path. Returns cached asset if already loaded.
		/// \param useSrgb If true, use sRGB format; otherwise linear.
		/// Format: raw .texr (magic, width, height, sRGB flag, RGBA pixels) ou PNG (8-bit RGBA).
		TextureHandle LoadTexture(std::string_view relativePath, bool useSrgb = false);

		/// M45.5 — Crée une texture GPU RGBA8 échantillonnable directement depuis un buffer
		/// mémoire (sans fichier disque). Utilisée autrefois par les atlas d'impostors (retirés le 31/12/2026)
		/// dont les pixels sont décodés du format .mipo en RAM. Réutilise EXACTEMENT le chemin
		/// de création d'image + view de \ref LoadTexture (image LINEAR host-visible, map +
		/// memcpy par ligne via rowPitch) via le helper interne `createSampledRgba8Texture`.
		/// Aucun cache (chaque appel crée un nouvel asset, libéré au \ref Destroy du registry).
		/// \param rgba    Pointeur vers `width*height*4` octets RGBA8.
		/// \param width   Largeur en texels (> 0).
		/// \param height  Hauteur en texels (> 0).
		/// \param useSrgb true = format sRGB (albedo, linéarisé au sample) ; false = UNORM
		///                (normales encodées, lues telles quelles).
		/// \return Handle invalide si device absent, args nuls/zéro, ou échec Vulkan.
		TextureHandle CreateTextureFromMemory(const uint8_t* rgba, uint32_t width, uint32_t height,
		                                      bool useSrgb);

		/// Charge une PNG pour blit plein écran vers la swapchain (canal BGRA si la surface est B8G8R8A8).
		/// Ignoré pour les .texr (même chargement que \ref LoadTexture).
		TextureHandle LoadTextureForPresentBlit(std::string_view relativePath, VkFormat swapchainColorFormat);

		/// Copie la PNG « pending » vers une image GPU OPTIMAL (requis pour \c vkCmdBlitImage sur la plupart des GPU).
		/// À appeler juste après \ref LoadTextureForPresentBlit si le handle est valide.
		bool FinalizePresentBlitTextureUpload(VkQueue graphicsQueue, uint32_t graphicsQueueFamilyIndex);

		/// Returns the mesh for the given id, or nullptr.
		MeshAsset* GetMesh(AssetId id) const;
		/// Returns the texture for the given id, or nullptr.
		TextureAsset* GetTexture(AssetId id) const;

		/// Releases all GPU resources and clears cache. Call on shutdown.
		void Destroy();

		/// Returns true if Init was called and Destroy has not been called.
		bool IsValid() const { return m_device != VK_NULL_HANDLE; }

	private:
		VkDevice m_device = VK_NULL_HANDLE;
		VkPhysicalDevice m_physicalDevice = VK_NULL_HANDLE;
		void* m_vmaAllocator = nullptr;
		const engine::core::Config* m_config = nullptr;
		/// Queue + famille pour les uploads device-local des meshes (cf. SetUploadContext).
		/// VK_NULL_HANDLE = repli HOST_VISIBLE (pas de staging).
		VkQueue m_uploadQueue = VK_NULL_HANDLE;
		uint32_t m_uploadQueueFamily = 0;

		AssetId m_nextMeshId = 1;
		AssetId m_nextTextureId = 1;
		std::unordered_map<std::string, AssetId> m_meshPathToId;
		std::unordered_map<std::string, AssetId> m_texturePathToId;
		std::unordered_map<AssetId, MeshAsset> m_meshes;
		std::unordered_map<AssetId, TextureAsset> m_textures;

		AssetId loadMeshInternal(std::string_view relativePath);
		AssetId loadTextureInternal(std::string_view relativePath, bool useSrgb, VkFormat presentBlitDstFormat = VK_FORMAT_UNDEFINED);

		/// Helper interne partagé : crée une VkImage 2D RGBA8 LINEAR host-visible
		/// échantillonnable, copie `pixels` (width*height*4 octets) ligne par ligne en
		/// respectant le `rowPitch` de la subresource, crée la view, et enregistre
		/// l'asset dans `m_textures`. C'est la factorisation EXACTE du chemin de upload
		/// déjà utilisé par les branches PNG (non-blit) et TEXR de `loadTextureInternal`
		/// (mêmes flags : TILING_LINEAR, USAGE_SAMPLED, INITIAL_PREINITIALIZED, mémoire
		/// HOST_VISIBLE|HOST_COHERENT). Réutilisé par `CreateTextureFromMemory`.
		/// \param format Format Vulkan (sRGB ou UNORM) déjà résolu par l'appelant.
		/// \param pixels Pointeur vers width*height*4 octets RGBA8.
		/// \return kInvalidAssetId en cas d'échec Vulkan (ressources libérées).
		AssetId createSampledRgba8Texture(uint32_t width, uint32_t height,
		                                  VkFormat format, const uint8_t* pixels);

		/// PERF.1 — Texture DEVICE_LOCAL, tuilage OPTIMAL, chaîne de mips complète
		/// (générée par blits linéaires), laissée en SHADER_READ_ONLY_OPTIMAL.
		/// Upload via staging sur m_uploadQueue, attente de fin (chargement).
		/// Utilisée par createSampledRgba8Texture quand SetUploadContext a été appelé.
		/// \return kInvalidAssetId si le format ne le permet pas ou en cas d'échec
		/// (ressources libérées ; l'appelant retombe sur le chemin LINEAR).
		AssetId createOptimalMippedTexture(uint32_t width, uint32_t height,
		                                   VkFormat format, const uint8_t* pixels);

		void ReleasePendingPresentBlitStaging();

		struct PendingPresentBlitUpload
		{
			AssetId textureId = kInvalidAssetId;
			VkBuffer stagingBuffer = VK_NULL_HANDLE;
			VkDeviceMemory stagingMemory = VK_NULL_HANDLE;
			uint32_t width = 0;
			uint32_t height = 0;
			VkFormat format = VK_FORMAT_UNDEFINED;
		};
		PendingPresentBlitUpload m_pendingPresentBlit{};
	};
}
