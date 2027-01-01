#include "src/client/render/LightingPass.h"
#include "src/client/render/PipelineCache.h"
#include "src/shared/core/Log.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>

namespace engine::render
{
	// -------------------------------------------------------------------------
	// Internal helpers
	// -------------------------------------------------------------------------

	namespace
	{
		/// Tampon « météo au sol » (binding 13, std430) : en-tête, hauteurs, cases, empreintes.
		/// Mêmes décalages que le bloc WeatherGround de lighting.frag.
		constexpr size_t kWeatherHeights = WeatherShelter::kSize * WeatherShelter::kSize;
		constexpr VkDeviceSize kWeatherHeightsAt = sizeof(WeatherGroundHeader);
		constexpr VkDeviceSize kWeatherCellsAt = kWeatherHeightsAt + kWeatherHeights * sizeof(float);
		constexpr VkDeviceSize kWeatherPrintsAt = kWeatherCellsAt + sizeof(SnowTracks::CellTable);
		constexpr VkDeviceSize kWeatherBytes = kWeatherPrintsAt + SnowTracks::kMaxPrints * sizeof(SnowPrintGpu);
		static_assert(kWeatherPrintsAt % 16 == 0, "empreintes alignées sur 16 octets (std430)");

		/// Creates a VkShaderModule from SPIR-V words.
		VkShaderModule CreateShaderModule(VkDevice device, const uint32_t* code, size_t wordCount)
		{
			VkShaderModuleCreateInfo info{};
			info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
			info.codeSize = wordCount * sizeof(uint32_t);
			info.pCode = code;
			VkShaderModule mod = VK_NULL_HANDLE;
			vkCreateShaderModule(device, &info, nullptr, &mod);
			return mod;
		}

		/// Computes the inverse of a 4x4 column-major matrix using Cramer's rule.
		/// \param m   Input matrix (16 floats, column-major).
		/// \param out Output inverse (16 floats, column-major).
		/// \return false if the matrix is singular (determinant ~ 0).
		bool Mat4Inverse(const float* m, float* out)
		{
			// Using the 2x2 sub-determinants approach (standard cofactor method).
			// Column-major: element at row r, col c is m[c*4 + r].
			const float a00 = m[0], a10 = m[1], a20 = m[2], a30 = m[3];
			const float a01 = m[4], a11 = m[5], a21 = m[6], a31 = m[7];
			const float a02 = m[8], a12 = m[9], a22 = m[10], a32 = m[11];
			const float a03 = m[12], a13 = m[13], a23 = m[14], a33 = m[15];

			const float b00 = a00 * a11 - a10 * a01;
			const float b01 = a00 * a21 - a20 * a01;
			const float b02 = a00 * a31 - a30 * a01;
			const float b03 = a10 * a21 - a20 * a11;
			const float b04 = a10 * a31 - a30 * a11;
			const float b05 = a20 * a31 - a30 * a21;
			const float b06 = a02 * a13 - a12 * a03;
			const float b07 = a02 * a23 - a22 * a03;
			const float b08 = a02 * a33 - a32 * a03;
			const float b09 = a12 * a23 - a22 * a13;
			const float b10 = a12 * a33 - a32 * a13;
			const float b11 = a22 * a33 - a32 * a23;

			const float det = b00 * b11 - b01 * b10 + b02 * b09 + b03 * b08 - b04 * b07 + b05 * b06;
			if (det > -1e-7f && det < 1e-7f)
				return false; // singular

			const float inv = 1.0f / det;

			out[0]  = ( a11 * b11 - a21 * b10 + a31 * b09) * inv;
			out[1]  = (-a10 * b11 + a20 * b10 - a30 * b09) * inv;
			out[2]  = ( a13 * b05 - a23 * b04 + a33 * b03) * inv;
			out[3]  = (-a12 * b05 + a22 * b04 - a32 * b03) * inv;
			out[4]  = (-a01 * b11 + a21 * b08 - a31 * b07) * inv;
			out[5]  = ( a00 * b11 - a20 * b08 + a30 * b07) * inv;
			out[6]  = (-a03 * b05 + a23 * b02 - a33 * b01) * inv;
			out[7]  = ( a02 * b05 - a22 * b02 + a32 * b01) * inv;
			out[8]  = ( a01 * b10 - a11 * b08 + a31 * b06) * inv;
			out[9]  = (-a00 * b10 + a10 * b08 - a30 * b06) * inv;
			out[10] = ( a03 * b04 - a13 * b02 + a33 * b00) * inv;
			out[11] = (-a02 * b04 + a12 * b02 - a32 * b00) * inv;
			out[12] = (-a01 * b09 + a11 * b07 - a21 * b06) * inv;
			out[13] = ( a00 * b09 - a10 * b07 + a20 * b06) * inv;
			out[14] = (-a03 * b03 + a13 * b01 - a23 * b00) * inv;
			out[15] = ( a02 * b03 - a12 * b01 + a22 * b00) * inv;

			return true;
		}

	} // anonymous namespace

	// -------------------------------------------------------------------------
	// LightingPass::Init
	// -------------------------------------------------------------------------

	bool LightingPass::Init(VkDevice device, VkPhysicalDevice physicalDevice,
		VkFormat sceneColorHDRFormat,
		const uint32_t* vertSpirv, size_t vertWordCount,
		const uint32_t* fragSpirv, size_t fragWordCount,
		uint32_t maxFrames,
		VkPipelineCache pipelineCache)
	{
		LOG_INFO(Render, "[LIGHT] Init enter");
		if (device == VK_NULL_HANDLE || !vertSpirv || !fragSpirv
			|| vertWordCount == 0 || fragWordCount == 0)
		{
			LOG_ERROR(Render, "LightingPass::Init: invalid arguments");
			return false;
		}

		m_maxFrames = maxFrames > 0 ? maxFrames : 1;

		// -----------------------------------------------------------------
		// 1. Render pass: 1 color attachment (SceneColor_HDR)
		// -----------------------------------------------------------------
		{
			VkAttachmentDescription colorAtt{};
			colorAtt.format         = sceneColorHDRFormat;
			colorAtt.samples        = VK_SAMPLE_COUNT_1_BIT;
			colorAtt.loadOp         = VK_ATTACHMENT_LOAD_OP_DONT_CARE; // fullscreen overwrite
			colorAtt.storeOp        = VK_ATTACHMENT_STORE_OP_STORE;
			colorAtt.stencilLoadOp  = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
			colorAtt.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
			colorAtt.initialLayout  = VK_IMAGE_LAYOUT_UNDEFINED;
			colorAtt.finalLayout    = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

			VkAttachmentReference colorRef = { 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };

			VkSubpassDescription subpass{};
			subpass.pipelineBindPoint    = VK_PIPELINE_BIND_POINT_GRAPHICS;
			subpass.colorAttachmentCount = 1;
			subpass.pColorAttachments    = &colorRef;

			// Dependency: wait for GBuffer writes (fragment + early fragment) before reading in fragment.
			VkSubpassDependency dep{};
			dep.srcSubpass    = VK_SUBPASS_EXTERNAL;
			dep.dstSubpass    = 0;
			dep.srcStageMask  = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT
				| VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT
				| VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
			dep.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT
				| VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
			dep.dstStageMask  = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
			dep.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

			VkRenderPassCreateInfo rpInfo{};
			rpInfo.sType           = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
			rpInfo.attachmentCount = 1;
			rpInfo.pAttachments    = &colorAtt;
			rpInfo.subpassCount    = 1;
			rpInfo.pSubpasses      = &subpass;
			rpInfo.dependencyCount = 1;
			rpInfo.pDependencies   = &dep;

			VkResult res = vkCreateRenderPass(device, &rpInfo, nullptr, &m_renderPass);
			LOG_INFO(Render, "[LIGHT] vkCreateRenderPass r={}", (int)res);
			if (res != VK_SUCCESS)
			{
				LOG_ERROR(Render, "LightingPass: vkCreateRenderPass failed: {}", static_cast<int>(res));
				return false;
			}
		}

		// -----------------------------------------------------------------
		// 2. Descriptor set layout: 10 combined image samplers (GBufA/B/C, Depth, irradiance, prefilter, BRDF LUT, SSAO_Blur, DecalOverlay, DDGI irradiance [M45.7])
		// -----------------------------------------------------------------
		{
			// 0..9 : COMBINED_IMAGE_SAMPLER count=1. 10 : 4 shadow maps (count=4).
			// 11 : UBO cascades. 12 : UBO point lights.
			std::array<VkDescriptorSetLayoutBinding, 14> bindings{};
			for (size_t i = 0; i < 10; ++i)
			{
				bindings[i].binding            = static_cast<uint32_t>(i);
				bindings[i].descriptorType     = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
				bindings[i].descriptorCount    = 1;
				bindings[i].stageFlags         = VK_SHADER_STAGE_FRAGMENT_BIT;
				bindings[i].pImmutableSamplers = nullptr;
			}
			bindings[10].binding            = 10;
			bindings[10].descriptorType     = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
			bindings[10].descriptorCount    = 4;
			bindings[10].stageFlags         = VK_SHADER_STAGE_FRAGMENT_BIT;
			bindings[10].pImmutableSamplers = nullptr;
			bindings[11].binding            = 11;
			bindings[11].descriptorType     = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
			bindings[11].descriptorCount    = 1;
			bindings[11].stageFlags         = VK_SHADER_STAGE_FRAGMENT_BIT;
			bindings[11].pImmutableSamplers = nullptr;
			// 12 : UBO point lights (std140, 2064 o).
			bindings[12].binding            = 12;
			bindings[12].descriptorType     = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
			bindings[12].descriptorCount    = 1;
			bindings[12].stageFlags         = VK_SHADER_STAGE_FRAGMENT_BIT;
			bindings[12].pImmutableSamplers = nullptr;

			// 13 : météo au sol (METEO.2, std430).
			bindings[13].binding            = 13;
			bindings[13].descriptorType     = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
			bindings[13].descriptorCount    = 1;
			bindings[13].stageFlags         = VK_SHADER_STAGE_FRAGMENT_BIT;
			bindings[13].pImmutableSamplers = nullptr;

			VkDescriptorSetLayoutCreateInfo layoutInfo{};
			layoutInfo.sType        = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
			layoutInfo.bindingCount = static_cast<uint32_t>(bindings.size());
			layoutInfo.pBindings    = bindings.data();

			VkResult res = vkCreateDescriptorSetLayout(device, &layoutInfo, nullptr, &m_descriptorSetLayout);
			if (res != VK_SUCCESS)
			{
				LOG_ERROR(Render, "LightingPass: vkCreateDescriptorSetLayout failed: {}", static_cast<int>(res));
				Destroy(device);
				return false;
			}
		}

		// -----------------------------------------------------------------
		// 3. Descriptor pool: maxFrames sets, 10 combined image samplers each
		// -----------------------------------------------------------------
		{
			// Par set : 10 (bindings 0-9) + 4 (binding 10) = 14 image samplers,
			// + 1 UNIFORM_BUFFER (binding 11).
			std::array<VkDescriptorPoolSize, 3> poolSizes{};
			poolSizes[0].type            = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
			poolSizes[0].descriptorCount = 14 * m_maxFrames;
			poolSizes[1].type            = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
			poolSizes[1].descriptorCount = 2 * m_maxFrames; // binding 11 (cascades) + binding 12 (point lights)
			poolSizes[2].type            = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
			poolSizes[2].descriptorCount = m_maxFrames; // binding 13 (météo au sol)

			VkDescriptorPoolCreateInfo poolInfo{};
			poolInfo.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
			poolInfo.poolSizeCount = static_cast<uint32_t>(poolSizes.size());
			poolInfo.pPoolSizes    = poolSizes.data();
			poolInfo.maxSets       = m_maxFrames;

			VkResult res = vkCreateDescriptorPool(device, &poolInfo, nullptr, &m_descriptorPool);
			if (res != VK_SUCCESS)
			{
				LOG_ERROR(Render, "LightingPass: vkCreateDescriptorPool failed: {}", static_cast<int>(res));
				Destroy(device);
				return false;
			}
		}

		// -----------------------------------------------------------------
		// 4. Allocate one descriptor set per frame
		// -----------------------------------------------------------------
		{
			std::vector<VkDescriptorSetLayout> layouts(m_maxFrames, m_descriptorSetLayout);

			VkDescriptorSetAllocateInfo allocInfo{};
			allocInfo.sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
			allocInfo.descriptorPool     = m_descriptorPool;
			allocInfo.descriptorSetCount = m_maxFrames;
			allocInfo.pSetLayouts        = layouts.data();

			m_descriptorSets.resize(m_maxFrames, VK_NULL_HANDLE);
			VkResult res = vkAllocateDescriptorSets(device, &allocInfo, m_descriptorSets.data());
			if (res != VK_SUCCESS)
			{
				LOG_ERROR(Render, "LightingPass: vkAllocateDescriptorSets failed: {}", static_cast<int>(res));
				Destroy(device);
				return false;
			}
		}

		// -----------------------------------------------------------------
		// 5. Samplers (nearest clamp for GBuffer; nearest clamp for depth)
		// -----------------------------------------------------------------
		{
			VkSamplerCreateInfo si{};
			si.sType        = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
			si.magFilter    = VK_FILTER_NEAREST;
			si.minFilter    = VK_FILTER_NEAREST;
			si.mipmapMode   = VK_SAMPLER_MIPMAP_MODE_NEAREST;
			si.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
			si.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
			si.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
			si.compareEnable = VK_FALSE;
			si.compareOp     = VK_COMPARE_OP_ALWAYS;
			si.maxLod        = 0.0f;

			VkResult res = vkCreateSampler(device, &si, nullptr, &m_sampler);
			if (res != VK_SUCCESS)
			{
				LOG_ERROR(Render, "LightingPass: vkCreateSampler (color) failed: {}", static_cast<int>(res));
				Destroy(device);
				return false;
			}

			// Depth sampler: identical settings, no compare enable (plain sampling).
			res = vkCreateSampler(device, &si, nullptr, &m_depthSampler);
			if (res != VK_SUCCESS)
			{
				LOG_ERROR(Render, "LightingPass: vkCreateSampler (depth) failed: {}", static_cast<int>(res));
				Destroy(device);
				return false;
			}

			// Sampler des shadow maps (binding 10) : nearest clamp, PAS de compare
			// (PCF + test profondeur faits manuellement dans lighting.frag).
			res = vkCreateSampler(device, &si, nullptr, &m_shadowSampler);
			if (res != VK_SUCCESS)
			{
				LOG_ERROR(Render, "LightingPass: vkCreateSampler (shadow) failed: {}", static_cast<int>(res));
				Destroy(device);
				return false;
			}
		}

		// -----------------------------------------------------------------
		// 5b. UBO cascades (binding 11), host-visible, un par frame in-flight
		// (272 o, mappé en permanence HOST_COHERENT). Repère : SsaoKernelNoise.cpp.
		// -----------------------------------------------------------------
		{
			VkPhysicalDeviceMemoryProperties memProps{};
			vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memProps);
			auto findMemoryType = [&](uint32_t typeBits, VkMemoryPropertyFlags want) -> uint32_t
			{
				for (uint32_t i = 0; i < memProps.memoryTypeCount; ++i)
					if ((typeBits & (1u << i)) &&
						(memProps.memoryTypes[i].propertyFlags & want) == want)
						return i;
				return UINT32_MAX;
			};

			m_shadowUboBuffers.resize(m_maxFrames, VK_NULL_HANDLE);
			m_shadowUboMemory.resize(m_maxFrames, VK_NULL_HANDLE);
			m_shadowUboMapped.resize(m_maxFrames, nullptr);

			for (uint32_t f = 0; f < m_maxFrames; ++f)
			{
				VkBufferCreateInfo bi{};
				bi.sType       = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
				bi.size        = sizeof(ShadowUbo);
				bi.usage       = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
				bi.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
				if (vkCreateBuffer(device, &bi, nullptr, &m_shadowUboBuffers[f]) != VK_SUCCESS)
				{
					LOG_ERROR(Render, "LightingPass: vkCreateBuffer (shadow UBO) failed");
					Destroy(device);
					return false;
				}

				VkMemoryRequirements memReq{};
				vkGetBufferMemoryRequirements(device, m_shadowUboBuffers[f], &memReq);
				const uint32_t memTypeIdx = findMemoryType(memReq.memoryTypeBits,
					VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
				if (memTypeIdx == UINT32_MAX)
				{
					LOG_ERROR(Render, "LightingPass: no host-visible memory type for shadow UBO");
					Destroy(device);
					return false;
				}

				VkMemoryAllocateInfo ai{};
				ai.sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
				ai.allocationSize  = memReq.size;
				ai.memoryTypeIndex = memTypeIdx;
				if (vkAllocateMemory(device, &ai, nullptr, &m_shadowUboMemory[f]) != VK_SUCCESS ||
					vkBindBufferMemory(device, m_shadowUboBuffers[f], m_shadowUboMemory[f], 0) != VK_SUCCESS ||
					vkMapMemory(device, m_shadowUboMemory[f], 0, sizeof(ShadowUbo), 0, &m_shadowUboMapped[f]) != VK_SUCCESS)
				{
					LOG_ERROR(Render, "LightingPass: shadow UBO alloc/bind/map failed");
					Destroy(device);
					return false;
				}
			}
		}

		// -----------------------------------------------------------------
		// 5c. UBO point lights (binding 12), host-visible, un par frame (2064 o,
		// mappé en permanence). Calque EXACT du bloc 5b.
		// -----------------------------------------------------------------
		{
			VkPhysicalDeviceMemoryProperties memProps{};
			vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memProps);
			auto findMemoryType = [&](uint32_t typeBits, VkMemoryPropertyFlags want) -> uint32_t
			{
				for (uint32_t i = 0; i < memProps.memoryTypeCount; ++i)
					if ((typeBits & (1u << i)) &&
						(memProps.memoryTypes[i].propertyFlags & want) == want)
						return i;
				return UINT32_MAX;
			};
			m_pointLightUboBuffers.resize(m_maxFrames, VK_NULL_HANDLE);
			m_pointLightUboMemory.resize(m_maxFrames, VK_NULL_HANDLE);
			m_pointLightUboMapped.resize(m_maxFrames, nullptr);
			for (uint32_t f = 0; f < m_maxFrames; ++f)
			{
				VkBufferCreateInfo bi{};
				bi.sType       = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
				bi.size        = sizeof(PointLightUbo);
				bi.usage       = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
				bi.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
				if (vkCreateBuffer(device, &bi, nullptr, &m_pointLightUboBuffers[f]) != VK_SUCCESS)
				{
					LOG_ERROR(Render, "LightingPass: vkCreateBuffer (point light UBO) failed");
					Destroy(device); return false;
				}
				VkMemoryRequirements memReq{};
				vkGetBufferMemoryRequirements(device, m_pointLightUboBuffers[f], &memReq);
				const uint32_t memTypeIdx = findMemoryType(memReq.memoryTypeBits,
					VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
				if (memTypeIdx == UINT32_MAX)
				{
					LOG_ERROR(Render, "LightingPass: no host-visible memory type for point light UBO");
					Destroy(device); return false;
				}
				VkMemoryAllocateInfo ai{};
				ai.sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
				ai.allocationSize  = memReq.size;
				ai.memoryTypeIndex = memTypeIdx;
				if (vkAllocateMemory(device, &ai, nullptr, &m_pointLightUboMemory[f]) != VK_SUCCESS ||
					vkBindBufferMemory(device, m_pointLightUboBuffers[f], m_pointLightUboMemory[f], 0) != VK_SUCCESS ||
					vkMapMemory(device, m_pointLightUboMemory[f], 0, sizeof(PointLightUbo), 0, &m_pointLightUboMapped[f]) != VK_SUCCESS)
				{
					LOG_ERROR(Render, "LightingPass: point light UBO alloc/bind/map failed");
					Destroy(device); return false;
				}
			}
		}

		// -----------------------------------------------------------------
		// 5d. Météo au sol (binding 13, METEO.2), host-visible, un par frame, mappé en
		// permanence. Même bloc que 5c, en tampon de stockage.
		// -----------------------------------------------------------------
		{
			VkPhysicalDeviceMemoryProperties memProps{};
			vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memProps);
			auto findMemoryType = [&](uint32_t typeBits, VkMemoryPropertyFlags want) -> uint32_t
			{
				for (uint32_t i = 0; i < memProps.memoryTypeCount; ++i)
					if ((typeBits & (1u << i)) &&
						(memProps.memoryTypes[i].propertyFlags & want) == want)
						return i;
				return UINT32_MAX;
			};
			m_weatherBuffers.resize(m_maxFrames, VK_NULL_HANDLE);
			m_weatherMemory.resize(m_maxFrames, VK_NULL_HANDLE);
			m_weatherMapped.resize(m_maxFrames, nullptr);
			for (uint32_t f = 0; f < m_maxFrames; ++f)
			{
				VkBufferCreateInfo bi{};
				bi.sType       = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
				bi.size        = kWeatherBytes;
				bi.usage       = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
				bi.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
				if (vkCreateBuffer(device, &bi, nullptr, &m_weatherBuffers[f]) != VK_SUCCESS)
				{
					LOG_ERROR(Render, "LightingPass: vkCreateBuffer (weather buffer) failed");
					Destroy(device); return false;
				}
				VkMemoryRequirements memReq{};
				vkGetBufferMemoryRequirements(device, m_weatherBuffers[f], &memReq);
				const uint32_t memTypeIdx = findMemoryType(memReq.memoryTypeBits,
					VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
				if (memTypeIdx == UINT32_MAX)
				{
					LOG_ERROR(Render, "LightingPass: no host-visible memory type for weather buffer");
					Destroy(device); return false;
				}
				VkMemoryAllocateInfo ai{};
				ai.sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
				ai.allocationSize  = memReq.size;
				ai.memoryTypeIndex = memTypeIdx;
				if (vkAllocateMemory(device, &ai, nullptr, &m_weatherMemory[f]) != VK_SUCCESS ||
					vkBindBufferMemory(device, m_weatherBuffers[f], m_weatherMemory[f], 0) != VK_SUCCESS ||
					vkMapMemory(device, m_weatherMemory[f], 0, kWeatherBytes, 0, &m_weatherMapped[f]) != VK_SUCCESS)
				{
					LOG_ERROR(Render, "LightingPass: weather buffer alloc/bind/map failed");
					Destroy(device); return false;
				}
			}
		}

		// -----------------------------------------------------------------
		// 6. Pipeline layout: descriptor set 0 + push constants (132 bytes, fragment)
		// -----------------------------------------------------------------
		{
			VkPushConstantRange pushRange{};
			pushRange.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
			pushRange.offset     = 0;
			pushRange.size       = static_cast<uint32_t>(sizeof(LightParams)); // 224 bytes (M45.7: champs DDGI ajoutés)

			VkPipelineLayoutCreateInfo layoutInfo{};
			layoutInfo.sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
			layoutInfo.setLayoutCount         = 1;
			layoutInfo.pSetLayouts            = &m_descriptorSetLayout;
			layoutInfo.pushConstantRangeCount = 1;
			layoutInfo.pPushConstantRanges    = &pushRange;

			VkResult res = vkCreatePipelineLayout(device, &layoutInfo, nullptr, &m_pipelineLayout);
			LOG_INFO(Render, "[LIGHT] vkCreatePipelineLayout r={}", (int)res);
			if (res != VK_SUCCESS)
			{
				LOG_ERROR(Render, "LightingPass: vkCreatePipelineLayout failed: {}", static_cast<int>(res));
				Destroy(device);
				return false;
			}
		}

		// -----------------------------------------------------------------
		// 7. Graphics pipeline: fullscreen triangle, no vertex input, no depth test
		// -----------------------------------------------------------------
		{
			VkShaderModule vertMod = CreateShaderModule(device, vertSpirv, vertWordCount);
			VkShaderModule fragMod = CreateShaderModule(device, fragSpirv, fragWordCount);
			if (vertMod == VK_NULL_HANDLE || fragMod == VK_NULL_HANDLE)
			{
				LOG_ERROR(Render, "LightingPass: shader module creation failed");
				if (vertMod) vkDestroyShaderModule(device, vertMod, nullptr);
				if (fragMod) vkDestroyShaderModule(device, fragMod, nullptr);
				Destroy(device);
				return false;
			}

			VkPipelineShaderStageCreateInfo stages[2]{};
			stages[0].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
			stages[0].stage  = VK_SHADER_STAGE_VERTEX_BIT;
			stages[0].module = vertMod;
			stages[0].pName  = "main";
			stages[1].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
			stages[1].stage  = VK_SHADER_STAGE_FRAGMENT_BIT;
			stages[1].module = fragMod;
			stages[1].pName  = "main";

			// No vertex input: fullscreen triangle generated from gl_VertexIndex.
			VkPipelineVertexInputStateCreateInfo vi{};
			vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

			VkPipelineInputAssemblyStateCreateInfo ia{};
			ia.sType    = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
			ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

			VkPipelineViewportStateCreateInfo vp{};
			vp.sType         = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
			vp.viewportCount = 1;
			vp.scissorCount  = 1;

			VkPipelineRasterizationStateCreateInfo rs{};
			rs.sType       = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
			rs.polygonMode = VK_POLYGON_MODE_FILL;
			rs.cullMode    = VK_CULL_MODE_NONE; // no culling for fullscreen triangle
			rs.frontFace   = VK_FRONT_FACE_COUNTER_CLOCKWISE;
			rs.lineWidth   = 1.0f;

			VkPipelineMultisampleStateCreateInfo ms{};
			ms.sType                = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
			ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

			// No depth test/write for the fullscreen lighting pass.
			VkPipelineDepthStencilStateCreateInfo ds{};
			ds.sType            = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
			ds.depthTestEnable  = VK_FALSE;
			ds.depthWriteEnable = VK_FALSE;

			VkPipelineColorBlendAttachmentState blendAtt{};
			blendAtt.blendEnable    = VK_FALSE;
			blendAtt.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT
				| VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

			VkPipelineColorBlendStateCreateInfo cb{};
			cb.sType           = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
			cb.attachmentCount = 1;
			cb.pAttachments    = &blendAtt;

			VkDynamicState dynStates[] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
			VkPipelineDynamicStateCreateInfo dyn{};
			dyn.sType             = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
			dyn.dynamicStateCount = 2;
			dyn.pDynamicStates    = dynStates;

			VkGraphicsPipelineCreateInfo gpInfo{};
			gpInfo.sType               = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
			gpInfo.stageCount          = 2;
			gpInfo.pStages             = stages;
			gpInfo.pVertexInputState   = &vi;
			gpInfo.pInputAssemblyState = &ia;
			gpInfo.pViewportState      = &vp;
			gpInfo.pRasterizationState = &rs;
			gpInfo.pMultisampleState   = &ms;
			gpInfo.pDepthStencilState  = &ds;
			gpInfo.pColorBlendState    = &cb;
			gpInfo.pDynamicState       = &dyn;
			gpInfo.layout              = m_pipelineLayout;
			gpInfo.renderPass          = m_renderPass;
			gpInfo.subpass             = 0;

			AssertPipelineCreationAllowed();
			PipelineCache::RegisterWarmupKey(HashGraphicsPsoKey(m_renderPass, 0, m_pipelineLayout, sceneColorHDRFormat, VK_FORMAT_UNDEFINED));
			VkResult res = vkCreateGraphicsPipelines(device, pipelineCache, 1, &gpInfo, nullptr, &m_pipeline);
			LOG_DEBUG(Render, "[LIGHT] vkCreateGraphicsPipelines r={}", (int)res);
			vkDestroyShaderModule(device, vertMod, nullptr);
			vkDestroyShaderModule(device, fragMod, nullptr);
			if (res != VK_SUCCESS)
			{
				LOG_ERROR(Render, "LightingPass: vkCreateGraphicsPipelines failed: {}", static_cast<int>(res));
				Destroy(device);
				return false;
			}
		}

		LOG_INFO(Render, "LightingPass: initialized (maxFrames={})", m_maxFrames);
		return true;
	}

	// -------------------------------------------------------------------------
	// LightingPass::Record
	// -------------------------------------------------------------------------

	void LightingPass::Record(VkDevice device, VkCommandBuffer cmd, Registry& registry,
		VkExtent2D extent,
		ResourceId idGBufA, ResourceId idGBufB, ResourceId idGBufC, ResourceId idDepth,
		ResourceId idSceneColorHDR, ResourceId idSsaoBlur, ResourceId idDecalOverlay,
		VkImageView irradianceView, VkSampler irradianceSampler,
		VkImageView prefilterView, VkSampler prefilterSampler,
		VkImageView brdfLutView, VkSampler brdfLutSampler,
		VkImageView ddgiIrradianceView, VkSampler ddgiSampler,
		const VkImageView shadowViews[4], const ShadowUbo& shadowData,
		const PointLightUbo& pointLightData,
		const WeatherGround& weatherGround,
		const LightParams& params, uint32_t frameIndex)
	{
		if (!IsValid() || extent.width == 0 || extent.height == 0)
			return;

		// Retrieve image views from the frame graph registry.
		VkImageView viewA    = registry.getImageView(idGBufA);
		VkImageView viewB    = registry.getImageView(idGBufB);
		VkImageView viewC    = registry.getImageView(idGBufC);
		VkImageView viewD    = registry.getImageView(idDepth);
		VkImageView viewHDR   = registry.getImageView(idSceneColorHDR);
		VkImageView viewSsao  = registry.getImageView(idSsaoBlur);
		VkImageView viewDecal = registry.getImageView(idDecalOverlay);

		if (viewA == VK_NULL_HANDLE || viewB == VK_NULL_HANDLE
			|| viewC == VK_NULL_HANDLE || viewD == VK_NULL_HANDLE
			|| viewHDR == VK_NULL_HANDLE || viewSsao == VK_NULL_HANDLE || viewDecal == VK_NULL_HANDLE)
		{
			LOG_WARN(Render, "LightingPass::Record: missing image views, skipping");
			return;
		}

		// IBL: when irradiance absent bind prefilter for slot 4 so descriptor valid; params.useIBL is 0.
		VkImageView irrView = (irradianceView != VK_NULL_HANDLE) ? irradianceView : prefilterView;
		VkSampler   irrSamp = (irradianceSampler != VK_NULL_HANDLE) ? irradianceSampler : prefilterSampler;
		if (prefilterView == VK_NULL_HANDLE) { prefilterView = viewA; prefilterSampler = m_sampler; }
		if (brdfLutView == VK_NULL_HANDLE) { brdfLutView = viewA; brdfLutSampler = m_sampler; }
		if (irrView == VK_NULL_HANDLE) { irrView = viewA; irrSamp = m_sampler; }

		// M45.7 — binding 9 (DDGI). Quand l'atlas DDGI est absent (chemin par
		// défaut, useDdgi=0), on lie un fallback valide (GBufferA + m_sampler) pour
		// garder le descriptor set valide. Le shader ne le lit JAMAIS dans ce cas
		// (gate `if (pc.useDdgi > 0.5)`), garantissant un rendu byte-identique.
		if (ddgiIrradianceView == VK_NULL_HANDLE) { ddgiIrradianceView = viewA; ddgiSampler = m_sampler; }
		if (ddgiSampler == VK_NULL_HANDLE) { ddgiSampler = m_sampler; }

		// binding 10 (4 shadow maps). Vue nulle => fallback GBufferA (viewA) ;
		// useShadows (shadowParams.x) vaudra 0 et le shader ne lira pas le fallback.
		VkImageView shView[4];
		for (int i = 0; i < 4; ++i)
			shView[i] = (shadowViews && shadowViews[i] != VK_NULL_HANDLE) ? shadowViews[i] : viewA;

		// ------------------------------------------------------------------
		// Update descriptor set for this frame with GBuffer + IBL views.
		// ------------------------------------------------------------------
		const uint32_t setIdx = frameIndex % m_maxFrames;
		VkDescriptorSet ds = m_descriptorSets[setIdx];

		std::array<VkDescriptorImageInfo, 14> imageInfos{};
		imageInfos[0] = { m_sampler,         viewA,   VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
		imageInfos[1] = { m_sampler,         viewB,   VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
		imageInfos[2] = { m_sampler,         viewC,   VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
		imageInfos[3] = { m_depthSampler,    viewD,   VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
		imageInfos[4] = { irrSamp,           irrView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
		imageInfos[5] = { prefilterSampler,  prefilterView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
		imageInfos[6] = { brdfLutSampler,    brdfLutView,   VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
		imageInfos[7] = { m_sampler,         viewSsao, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
		imageInfos[8] = { m_sampler,         viewDecal, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
		imageInfos[9] = { ddgiSampler,       ddgiIrradianceView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL }; // M45.7 DDGI
		for (int i = 0; i < 4; ++i)
			imageInfos[10 + i] = { m_shadowSampler, shView[i], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };

		std::memcpy(m_shadowUboMapped[setIdx], &shadowData, sizeof(ShadowUbo));
		VkDescriptorBufferInfo shadowBufInfo{};
		shadowBufInfo.buffer = m_shadowUboBuffers[setIdx];
		shadowBufInfo.offset = 0;
		shadowBufInfo.range  = sizeof(ShadowUbo);

		std::memcpy(m_pointLightUboMapped[setIdx], &pointLightData, sizeof(PointLightUbo));
		VkDescriptorBufferInfo pointLightBufInfo{};
		pointLightBufInfo.buffer = m_pointLightUboBuffers[setIdx];
		pointLightBufInfo.offset = 0;
		pointLightBufInfo.range  = sizeof(PointLightUbo);

		// Météo au sol : la grille et les empreintes ne sont copiées que si l'en-tête les annonce.
		{
			auto* dst = static_cast<uint8_t*>(m_weatherMapped[setIdx]);
			WeatherGroundHeader header = weatherGround.header;
			if (weatherGround.shelter == nullptr)
				header.ground[1] = header.grid[3] = 0.0f;
			if (weatherGround.cells == nullptr || weatherGround.prints == nullptr || weatherGround.prints->empty())
				header.extra[0] = 0.0f;
			std::memcpy(dst, &header, sizeof(header));
			if (header.ground[1] > 0.0f)
				std::memcpy(dst + kWeatherHeightsAt, weatherGround.shelter->Heights().data(), kWeatherHeights * sizeof(float));
			if (header.extra[0] > 0.0f)
			{
				std::memcpy(dst + kWeatherCellsAt, weatherGround.cells->data(), sizeof(SnowTracks::CellTable));
				std::memcpy(dst + kWeatherPrintsAt, weatherGround.prints->data(),
					std::min(weatherGround.prints->size(), SnowTracks::kMaxPrints) * sizeof(SnowPrintGpu));
			}
		}
		VkDescriptorBufferInfo weatherBufInfo{};
		weatherBufInfo.buffer = m_weatherBuffers[setIdx];
		weatherBufInfo.offset = 0;
		weatherBufInfo.range  = kWeatherBytes;

		std::array<VkWriteDescriptorSet, 14> writes{};
		for (size_t i = 0; i < 10; ++i)
		{
			writes[i].sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
			writes[i].dstSet          = ds;
			writes[i].dstBinding      = static_cast<uint32_t>(i);
			writes[i].dstArrayElement = 0;
			writes[i].descriptorCount = 1;
			writes[i].descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
			writes[i].pImageInfo      = &imageInfos[i];
		}
		writes[10].sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
		writes[10].dstSet          = ds;
		writes[10].dstBinding      = 10;
		writes[10].dstArrayElement = 0;
		writes[10].descriptorCount = 4;
		writes[10].descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
		writes[10].pImageInfo      = &imageInfos[10];
		writes[11].sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
		writes[11].dstSet          = ds;
		writes[11].dstBinding      = 11;
		writes[11].dstArrayElement = 0;
		writes[11].descriptorCount = 1;
		writes[11].descriptorType  = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
		writes[11].pBufferInfo     = &shadowBufInfo;
		writes[12].sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
		writes[12].dstSet          = ds;
		writes[12].dstBinding      = 12;
		writes[12].dstArrayElement = 0;
		writes[12].descriptorCount = 1;
		writes[12].descriptorType  = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
		writes[12].pBufferInfo     = &pointLightBufInfo;
		writes[13].sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
		writes[13].dstSet          = ds;
		writes[13].dstBinding      = 13;
		writes[13].dstArrayElement = 0;
		writes[13].descriptorCount = 1;
		writes[13].descriptorType  = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
		writes[13].pBufferInfo     = &weatherBufInfo;

		vkUpdateDescriptorSets(device, static_cast<uint32_t>(writes.size()), writes.data(), 0, nullptr);

		// ------------------------------------------------------------------
		// Audit 2026-06-10 (Lot B2) — cache framebuffer (pattern WaterPass) :
		// l'ancien framebuffer temporaire était détruit avant le vkQueueSubmit (UB).
		// ------------------------------------------------------------------
		FramebufferKey fbKey{ viewHDR, extent.width, extent.height };
		VkFramebuffer fb = VK_NULL_HANDLE;
		auto fbIt = m_framebufferCache.find(fbKey);
		if (fbIt != m_framebufferCache.end())
		{
			fb = fbIt->second;
		}
		else
		{
			VkFramebufferCreateInfo fbInfo{};
			fbInfo.sType           = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
			fbInfo.renderPass      = m_renderPass;
			fbInfo.attachmentCount = 1;
			fbInfo.pAttachments    = &viewHDR;
			fbInfo.width           = extent.width;
			fbInfo.height          = extent.height;
			fbInfo.layers          = 1;
			VkResult res = vkCreateFramebuffer(device, &fbInfo, nullptr, &fb);
			if (res != VK_SUCCESS)
			{
				LOG_ERROR(Render, "LightingPass::Record: vkCreateFramebuffer failed: {}", static_cast<int>(res));
				return;
			}
			m_framebufferCache[fbKey] = fb;
		}

		// ------------------------------------------------------------------
		// Begin render pass.
		// ------------------------------------------------------------------
		VkClearValue clearVal{};
		clearVal.color = { { 0.0f, 0.0f, 0.0f, 1.0f } };

		VkRenderPassBeginInfo rpBegin{};
		rpBegin.sType           = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
		rpBegin.renderPass      = m_renderPass;
		rpBegin.framebuffer     = fb;
		rpBegin.renderArea      = { { 0, 0 }, extent };
		rpBegin.clearValueCount = 1;
		rpBegin.pClearValues    = &clearVal;

		vkCmdBeginRenderPass(cmd, &rpBegin, VK_SUBPASS_CONTENTS_INLINE);

		vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipeline);
		vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS,
			m_pipelineLayout, 0, 1, &ds, 0, nullptr);

		VkViewport viewport{};
		viewport.width    = static_cast<float>(extent.width);
		viewport.height   = static_cast<float>(extent.height);
		viewport.minDepth = 0.0f;
		viewport.maxDepth = 1.0f;
		vkCmdSetViewport(cmd, 0, 1, &viewport);
		VkRect2D scissor = { { 0, 0 }, extent };
		vkCmdSetScissor(cmd, 0, 1, &scissor);

		// Push constants: invVP + camera/light params (128 bytes, fragment stage).
		vkCmdPushConstants(cmd, m_pipelineLayout, VK_SHADER_STAGE_FRAGMENT_BIT,
			0, static_cast<uint32_t>(sizeof(LightParams)), &params);

		// Draw fullscreen triangle (3 vertices, no vertex buffer).
		vkCmdDraw(cmd, 3, 1, 0, 0);

		vkCmdEndRenderPass(cmd);
	}

	// -------------------------------------------------------------------------
	// LightingPass::InvalidateFramebufferCache
	// -------------------------------------------------------------------------

	// Audit 2026-06-10 (Lot B2) — détruit les framebuffers cachés (pattern WaterPass).
	void LightingPass::InvalidateFramebufferCache(VkDevice device)
	{
		if (device == VK_NULL_HANDLE) return;

		for (auto& kv : m_framebufferCache)
		{
			if (kv.second != VK_NULL_HANDLE)
				vkDestroyFramebuffer(device, kv.second, nullptr);
		}
		m_framebufferCache.clear();
	}

	// -------------------------------------------------------------------------
	// LightingPass::Destroy
	// -------------------------------------------------------------------------

	void LightingPass::Destroy(VkDevice device)
	{
		if (device == VK_NULL_HANDLE)
		{
			LOG_INFO(Render, "[LightingPass] Destroyed");
			return;
		}

		// Lot B2 : vider le cache de framebuffers avant de détruire le render pass.
		InvalidateFramebufferCache(device);

		if (m_pipeline != VK_NULL_HANDLE)
		{
			vkDestroyPipeline(device, m_pipeline, nullptr);
			m_pipeline = VK_NULL_HANDLE;
		}
		if (m_pipelineLayout != VK_NULL_HANDLE)
		{
			vkDestroyPipelineLayout(device, m_pipelineLayout, nullptr);
			m_pipelineLayout = VK_NULL_HANDLE;
		}
		if (m_depthSampler != VK_NULL_HANDLE)
		{
			vkDestroySampler(device, m_depthSampler, nullptr);
			m_depthSampler = VK_NULL_HANDLE;
		}
		if (m_sampler != VK_NULL_HANDLE)
		{
			vkDestroySampler(device, m_sampler, nullptr);
			m_sampler = VK_NULL_HANDLE;
		}
		if (m_shadowSampler != VK_NULL_HANDLE)
		{
			vkDestroySampler(device, m_shadowSampler, nullptr);
			m_shadowSampler = VK_NULL_HANDLE;
		}
		for (size_t f = 0; f < m_shadowUboBuffers.size(); ++f)
		{
			if (m_shadowUboBuffers[f] != VK_NULL_HANDLE)
				vkDestroyBuffer(device, m_shadowUboBuffers[f], nullptr);
			if (m_shadowUboMemory[f] != VK_NULL_HANDLE)
				vkFreeMemory(device, m_shadowUboMemory[f], nullptr); // unmappe implicitement
		}
		m_shadowUboBuffers.clear();
		m_shadowUboMemory.clear();
		m_shadowUboMapped.clear();
		for (size_t f = 0; f < m_pointLightUboBuffers.size(); ++f)
		{
			if (m_pointLightUboBuffers[f] != VK_NULL_HANDLE)
				vkDestroyBuffer(device, m_pointLightUboBuffers[f], nullptr);
			if (m_pointLightUboMemory[f] != VK_NULL_HANDLE)
				vkFreeMemory(device, m_pointLightUboMemory[f], nullptr);
		}
		m_pointLightUboBuffers.clear();
		m_pointLightUboMemory.clear();
		m_pointLightUboMapped.clear();
		for (size_t f = 0; f < m_weatherBuffers.size(); ++f)
		{
			if (m_weatherBuffers[f] != VK_NULL_HANDLE)
				vkDestroyBuffer(device, m_weatherBuffers[f], nullptr);
			if (m_weatherMemory[f] != VK_NULL_HANDLE)
				vkFreeMemory(device, m_weatherMemory[f], nullptr);
		}
		m_weatherBuffers.clear();
		m_weatherMemory.clear();
		m_weatherMapped.clear();
		// Descriptor sets are implicitly freed when the pool is destroyed.
		m_descriptorSets.clear();
		if (m_descriptorPool != VK_NULL_HANDLE)
		{
			vkDestroyDescriptorPool(device, m_descriptorPool, nullptr);
			m_descriptorPool = VK_NULL_HANDLE;
		}
		if (m_descriptorSetLayout != VK_NULL_HANDLE)
		{
			vkDestroyDescriptorSetLayout(device, m_descriptorSetLayout, nullptr);
			m_descriptorSetLayout = VK_NULL_HANDLE;
		}
		if (m_renderPass != VK_NULL_HANDLE)
		{
			vkDestroyRenderPass(device, m_renderPass, nullptr);
			m_renderPass = VK_NULL_HANDLE;
		}
		LOG_INFO(Render, "[LightingPass] Destroyed");
	}

} // namespace engine::render
