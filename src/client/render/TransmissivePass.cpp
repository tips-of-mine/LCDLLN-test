// src/client/render/TransmissivePass.cpp — matériaux transmissifs (05/12/2026).
#include "src/client/render/TransmissivePass.h"
#include "src/client/render/PipelineCache.h"
#include "src/client/render/PsoKey.h"
#include "src/shared/core/Log.h"

#include <vulkan/vulkan_core.h>

#include <cstring>
#include <vector>

namespace engine::render
{
	namespace
	{
		VkShaderModule CreateShaderModule(VkDevice device, const uint32_t* code, size_t wordCount)
		{
			VkShaderModuleCreateInfo info{};
			info.sType    = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
			info.codeSize = wordCount * sizeof(uint32_t);
			info.pCode    = code;
			VkShaderModule mod = VK_NULL_HANDLE;
			vkCreateShaderModule(device, &info, nullptr, &mod);
			return mod;
		}

		VkSampler CreateClampSampler(VkDevice device, VkFilter filter)
		{
			VkSamplerCreateInfo si{};
			si.sType        = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
			si.magFilter    = filter;
			si.minFilter    = filter;
			si.mipmapMode   = VK_SAMPLER_MIPMAP_MODE_NEAREST;
			si.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
			si.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
			si.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
			si.maxLod       = 0.0f;
			VkSampler s = VK_NULL_HANDLE;
			vkCreateSampler(device, &si, nullptr, &s);
			return s;
		}

		constexpr uint32_t kSceneBindingCount = 2; // couleur + profondeur de la scène
	} // namespace

	bool TransmissivePass::Init(VkDevice device, VkFormat sceneColorHDRFormat,
		const uint32_t* vertSpirv, size_t vertWordCount,
		const uint32_t* fragSpirv, size_t fragWordCount,
		VkDescriptorSetLayout materialSetLayout,
		uint32_t maxFrames,
		VkPipelineCache pipelineCache)
	{
		if (device == VK_NULL_HANDLE || !vertSpirv || !fragSpirv || vertWordCount == 0 || fragWordCount == 0
			|| materialSetLayout == VK_NULL_HANDLE)
		{
			LOG_WARN(Render, "[TransmissivePass] Init ignorée : arguments invalides (shaders ou matériaux absents)");
			return false;
		}
		m_maxFrames = (maxFrames > 0) ? maxFrames : 1u;

		// 1. Render pass : SceneColor_HDR_PostWater en LOAD (la scène y est déjà copiée).
		{
			VkAttachmentDescription colorAtt{};
			colorAtt.format         = sceneColorHDRFormat;
			colorAtt.samples        = VK_SAMPLE_COUNT_1_BIT;
			colorAtt.loadOp         = VK_ATTACHMENT_LOAD_OP_LOAD;
			colorAtt.storeOp        = VK_ATTACHMENT_STORE_OP_STORE;
			colorAtt.stencilLoadOp  = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
			colorAtt.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
			colorAtt.initialLayout  = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
			colorAtt.finalLayout    = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
			VkAttachmentReference colorRef = { 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
			VkSubpassDescription subpass{};
			subpass.pipelineBindPoint    = VK_PIPELINE_BIND_POINT_GRAPHICS;
			subpass.colorAttachmentCount = 1;
			subpass.pColorAttachments    = &colorRef;
			VkSubpassDependency dep{};
			dep.srcSubpass    = VK_SUBPASS_EXTERNAL;
			dep.dstSubpass    = 0;
			dep.srcStageMask  = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT
				| VK_PIPELINE_STAGE_TRANSFER_BIT;
			dep.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_TRANSFER_WRITE_BIT;
			dep.dstStageMask  = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
			dep.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_READ_BIT;
			VkRenderPassCreateInfo rpInfo{};
			rpInfo.sType           = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
			rpInfo.attachmentCount = 1;
			rpInfo.pAttachments    = &colorAtt;
			rpInfo.subpassCount    = 1;
			rpInfo.pSubpasses      = &subpass;
			rpInfo.dependencyCount = 1;
			rpInfo.pDependencies   = &dep;
			if (vkCreateRenderPass(device, &rpInfo, nullptr, &m_renderPass) != VK_SUCCESS)
			{
				LOG_ERROR(Render, "[TransmissivePass] vkCreateRenderPass a échoué");
				Destroy(device); return false;
			}
		}

		// 2. Set 1 : couleur et profondeur de la scène ; un jeu par frame.
		{
			VkDescriptorSetLayoutBinding b[kSceneBindingCount]{};
			for (uint32_t i = 0; i < kSceneBindingCount; ++i)
			{
				b[i].binding         = i;
				b[i].descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
				b[i].descriptorCount = 1;
				b[i].stageFlags      = VK_SHADER_STAGE_FRAGMENT_BIT;
			}
			VkDescriptorSetLayoutCreateInfo li{};
			li.sType        = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
			li.bindingCount = kSceneBindingCount;
			li.pBindings    = b;
			if (vkCreateDescriptorSetLayout(device, &li, nullptr, &m_sceneSetLayout) != VK_SUCCESS)
			{
				LOG_ERROR(Render, "[TransmissivePass] vkCreateDescriptorSetLayout a échoué");
				Destroy(device); return false;
			}
			VkDescriptorPoolSize size{ VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, kSceneBindingCount * m_maxFrames };
			VkDescriptorPoolCreateInfo pi{};
			pi.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
			pi.poolSizeCount = 1;
			pi.pPoolSizes    = &size;
			pi.maxSets       = m_maxFrames;
			if (vkCreateDescriptorPool(device, &pi, nullptr, &m_descriptorPool) != VK_SUCCESS)
			{
				LOG_ERROR(Render, "[TransmissivePass] vkCreateDescriptorPool a échoué");
				Destroy(device); return false;
			}
			std::vector<VkDescriptorSetLayout> layouts(m_maxFrames, m_sceneSetLayout);
			VkDescriptorSetAllocateInfo ai{};
			ai.sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
			ai.descriptorPool     = m_descriptorPool;
			ai.descriptorSetCount = m_maxFrames;
			ai.pSetLayouts        = layouts.data();
			m_sceneSets.assign(m_maxFrames, VK_NULL_HANDLE);
			if (vkAllocateDescriptorSets(device, &ai, m_sceneSets.data()) != VK_SUCCESS)
			{
				LOG_ERROR(Render, "[TransmissivePass] vkAllocateDescriptorSets a échoué");
				Destroy(device); return false;
			}
		}

		m_sceneColorSampler = CreateClampSampler(device, VK_FILTER_LINEAR);
		m_sceneDepthSampler = CreateClampSampler(device, VK_FILTER_NEAREST);
		if (m_sceneColorSampler == VK_NULL_HANDLE || m_sceneDepthSampler == VK_NULL_HANDLE)
		{
			LOG_ERROR(Render, "[TransmissivePass] vkCreateSampler a échoué");
			Destroy(device); return false;
		}

		// 3. Pipeline layout : set 0 = matériaux bindless, set 1 = scène ; 128 o de push constants.
		{
			VkPushConstantRange pc{};
			pc.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
			pc.size       = static_cast<uint32_t>(sizeof(TransmissivePushConstants));
			const VkDescriptorSetLayout sets[2] = { materialSetLayout, m_sceneSetLayout };
			VkPipelineLayoutCreateInfo li{};
			li.sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
			li.setLayoutCount         = 2;
			li.pSetLayouts            = sets;
			li.pushConstantRangeCount = 1;
			li.pPushConstantRanges    = &pc;
			if (vkCreatePipelineLayout(device, &li, nullptr, &m_pipelineLayout) != VK_SUCCESS)
			{
				LOG_ERROR(Render, "[TransmissivePass] vkCreatePipelineLayout a échoué");
				Destroy(device); return false;
			}
		}

		// 4. Pipeline : même format de sommet / d'instance que GeometryPass, sans test ni
		//    écriture de profondeur matériels (test manuel dans le shader), sans mélange
		//    (le shader écrit la couleur finale), sans culling (faces arrière écartées par
		//    la normale dans le shader).
		{
			VkShaderModule vertMod = CreateShaderModule(device, vertSpirv, vertWordCount);
			VkShaderModule fragMod = CreateShaderModule(device, fragSpirv, fragWordCount);
			if (vertMod == VK_NULL_HANDLE || fragMod == VK_NULL_HANDLE)
			{
				LOG_ERROR(Render, "[TransmissivePass] création des modules de shader impossible");
				if (vertMod != VK_NULL_HANDLE) vkDestroyShaderModule(device, vertMod, nullptr);
				if (fragMod != VK_NULL_HANDLE) vkDestroyShaderModule(device, fragMod, nullptr);
				Destroy(device); return false;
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

			VkVertexInputAttributeDescription attrs[8] = {};
			attrs[0] = { 0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0 };
			attrs[1] = { 1, 0, VK_FORMAT_R32G32B32_SFLOAT, 12 };
			attrs[2] = { 2, 0, VK_FORMAT_R32G32_SFLOAT, 24 };
			attrs[3] = { 3, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 32 };
			attrs[4] = { 4, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 0 };
			attrs[5] = { 5, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 16 };
			attrs[6] = { 6, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 32 };
			attrs[7] = { 7, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 48 };
			VkVertexInputBindingDescription bindings[2] = {};
			bindings[0] = { 0, 48, VK_VERTEX_INPUT_RATE_VERTEX };
			bindings[1] = { 1, kInstanceMatrixSizeBytes, VK_VERTEX_INPUT_RATE_INSTANCE };
			VkPipelineVertexInputStateCreateInfo vi{};
			vi.sType                           = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
			vi.vertexBindingDescriptionCount   = 2;
			vi.pVertexBindingDescriptions      = bindings;
			vi.vertexAttributeDescriptionCount = 8;
			vi.pVertexAttributeDescriptions    = attrs;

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
			rs.cullMode    = VK_CULL_MODE_NONE;
			rs.frontFace   = VK_FRONT_FACE_CLOCKWISE;
			rs.lineWidth   = 1.0f;
			VkPipelineMultisampleStateCreateInfo ms{};
			ms.sType                = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
			ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
			VkPipelineDepthStencilStateCreateInfo ds{};
			ds.sType          = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
			ds.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
			VkPipelineColorBlendAttachmentState blend{};
			blend.blendEnable    = VK_FALSE;
			blend.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT
				| VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
			VkPipelineColorBlendStateCreateInfo cb{};
			cb.sType           = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
			cb.attachmentCount = 1;
			cb.pAttachments    = &blend;
			VkDynamicState dynStates[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
			VkPipelineDynamicStateCreateInfo dyn{};
			dyn.sType             = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
			dyn.dynamicStateCount = 2;
			dyn.pDynamicStates    = dynStates;

			VkGraphicsPipelineCreateInfo pi{};
			pi.sType               = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
			pi.stageCount          = 2;
			pi.pStages             = stages;
			pi.pVertexInputState   = &vi;
			pi.pInputAssemblyState = &ia;
			pi.pViewportState      = &vp;
			pi.pRasterizationState = &rs;
			pi.pMultisampleState   = &ms;
			pi.pDepthStencilState  = &ds;
			pi.pColorBlendState    = &cb;
			pi.pDynamicState       = &dyn;
			pi.layout              = m_pipelineLayout;
			pi.renderPass          = m_renderPass;
			pi.subpass             = 0;

			AssertPipelineCreationAllowed();
			PipelineCache::RegisterWarmupKey(HashGraphicsPsoKey(
				m_renderPass, 0, m_pipelineLayout, sceneColorHDRFormat, VK_FORMAT_UNDEFINED));
			const VkResult r = vkCreateGraphicsPipelines(device, pipelineCache, 1, &pi, nullptr, &m_pipeline);
			vkDestroyShaderModule(device, vertMod, nullptr);
			vkDestroyShaderModule(device, fragMod, nullptr);
			if (r != VK_SUCCESS)
			{
				LOG_ERROR(Render, "[TransmissivePass] vkCreateGraphicsPipelines a échoué : {}", static_cast<int>(r));
				m_pipeline = VK_NULL_HANDLE;
				Destroy(device); return false;
			}
		}

		LOG_INFO(Render, "[TransmissivePass] Init OK (maxFrames={})", m_maxFrames);
		return true;
	}

	void TransmissivePass::Destroy(VkDevice device)
	{
		if (device == VK_NULL_HANDLE) return;
		InvalidateFramebufferCache(device);
		if (m_pipeline != VK_NULL_HANDLE) { vkDestroyPipeline(device, m_pipeline, nullptr); m_pipeline = VK_NULL_HANDLE; }
		if (m_pipelineLayout != VK_NULL_HANDLE) { vkDestroyPipelineLayout(device, m_pipelineLayout, nullptr); m_pipelineLayout = VK_NULL_HANDLE; }
		if (m_descriptorPool != VK_NULL_HANDLE) { vkDestroyDescriptorPool(device, m_descriptorPool, nullptr); m_descriptorPool = VK_NULL_HANDLE; }
		m_sceneSets.clear();
		if (m_sceneSetLayout != VK_NULL_HANDLE) { vkDestroyDescriptorSetLayout(device, m_sceneSetLayout, nullptr); m_sceneSetLayout = VK_NULL_HANDLE; }
		if (m_sceneColorSampler != VK_NULL_HANDLE) { vkDestroySampler(device, m_sceneColorSampler, nullptr); m_sceneColorSampler = VK_NULL_HANDLE; }
		if (m_sceneDepthSampler != VK_NULL_HANDLE) { vkDestroySampler(device, m_sceneDepthSampler, nullptr); m_sceneDepthSampler = VK_NULL_HANDLE; }
		if (m_renderPass != VK_NULL_HANDLE) { vkDestroyRenderPass(device, m_renderPass, nullptr); m_renderPass = VK_NULL_HANDLE; }
	}

	void TransmissivePass::InvalidateFramebufferCache(VkDevice device)
	{
		if (device == VK_NULL_HANDLE) return;
		for (auto& kv : m_framebufferCache)
			if (kv.second != VK_NULL_HANDLE)
				vkDestroyFramebuffer(device, kv.second, nullptr);
		m_framebufferCache.clear();
	}

	void TransmissivePass::Record(VkDevice device, VkCommandBuffer cmd, Registry& registry, VkExtent2D extent,
		ResourceId idSceneColorIn, ResourceId idSceneDepth, ResourceId idSceneColorOut,
		const TransmissivePushConstants& paramsBase,
		const InstanceBatch* batches, uint32_t batchCount, VkBuffer instanceBuffer,
		uint32_t frameIndex)
	{
		if (!IsValid() || batches == nullptr || batchCount == 0 || instanceBuffer == VK_NULL_HANDLE) return;
		if (frameIndex >= m_maxFrames || extent.width == 0 || extent.height == 0) return;

		const VkImageView outView   = registry.getImageView(idSceneColorOut);
		const VkImageView colorView = registry.getImageView(idSceneColorIn);
		const VkImageView depthView = registry.getImageView(idSceneDepth);
		if (outView == VK_NULL_HANDLE || colorView == VK_NULL_HANDLE || depthView == VK_NULL_HANDLE) return;

		{
			VkDescriptorImageInfo info[kSceneBindingCount]{};
			info[0] = { m_sceneColorSampler, colorView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
			info[1] = { m_sceneDepthSampler, depthView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
			VkWriteDescriptorSet writes[kSceneBindingCount]{};
			for (uint32_t i = 0; i < kSceneBindingCount; ++i)
			{
				writes[i].sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
				writes[i].dstSet          = m_sceneSets[frameIndex];
				writes[i].dstBinding      = i;
				writes[i].descriptorCount = 1;
				writes[i].descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
				writes[i].pImageInfo      = &info[i];
			}
			vkUpdateDescriptorSets(device, kSceneBindingCount, writes, 0, nullptr);
		}

		const FramebufferKey key{ outView, extent.width, extent.height };
		VkFramebuffer fb = VK_NULL_HANDLE;
		if (auto it = m_framebufferCache.find(key); it != m_framebufferCache.end())
			fb = it->second;
		else
		{
			VkFramebufferCreateInfo fbi{};
			fbi.sType           = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
			fbi.renderPass      = m_renderPass;
			fbi.attachmentCount = 1;
			fbi.pAttachments    = &outView;
			fbi.width           = extent.width;
			fbi.height          = extent.height;
			fbi.layers          = 1;
			if (vkCreateFramebuffer(device, &fbi, nullptr, &fb) != VK_SUCCESS)
			{
				LOG_WARN(Render, "[TransmissivePass] vkCreateFramebuffer a échoué");
				return;
			}
			m_framebufferCache[key] = fb;
		}

		VkRenderPassBeginInfo rpb{};
		rpb.sType             = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
		rpb.renderPass        = m_renderPass;
		rpb.framebuffer       = fb;
		rpb.renderArea.extent = extent;
		vkCmdBeginRenderPass(cmd, &rpb, VK_SUBPASS_CONTENTS_INLINE);
		const VkViewport viewport{ 0.0f, 0.0f, static_cast<float>(extent.width), static_cast<float>(extent.height), 0.0f, 1.0f };
		vkCmdSetViewport(cmd, 0, 1, &viewport);
		const VkRect2D scissor{ { 0, 0 }, extent };
		vkCmdSetScissor(cmd, 0, 1, &scissor);
		vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipeline);
		vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipelineLayout, 1, 1, &m_sceneSets[frameIndex], 0, nullptr);

		TransmissivePushConstants pc = paramsBase;
		pc.screen[0] = 1.0f / static_cast<float>(extent.width);
		pc.screen[1] = 1.0f / static_cast<float>(extent.height);
		VkDescriptorSet boundMaterialSet = VK_NULL_HANDLE;
		for (uint32_t i = 0; i < batchCount; ++i)
		{
			const InstanceBatch& b = batches[i];
			if (!b.mesh || b.instanceCount == 0 || b.mesh->vertexBuffer == VK_NULL_HANDLE
				|| b.mesh->indexBuffer == VK_NULL_HANDLE || b.materialDescriptorSet == VK_NULL_HANDLE)
				continue;
			const uint32_t indexCount = b.mesh->GetLodIndexCount(b.lodLevel);
			if (indexCount == 0) continue;
			if (b.materialDescriptorSet != boundMaterialSet)
			{
				boundMaterialSet = b.materialDescriptorSet;
				vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipelineLayout, 0, 1, &boundMaterialSet, 0, nullptr);
			}
			pc.screen[2] = static_cast<float>(b.materialIndex);
			vkCmdPushConstants(cmd, m_pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0,
				sizeof(TransmissivePushConstants), &pc);
			const VkBuffer vb[2] = { b.mesh->vertexBuffer, instanceBuffer };
			const VkDeviceSize offs[2] = { 0, static_cast<VkDeviceSize>(b.instanceBufferOffset) };
			vkCmdBindVertexBuffers(cmd, 0, 2, vb, offs);
			vkCmdBindIndexBuffer(cmd, b.mesh->indexBuffer, 0, VK_INDEX_TYPE_UINT32);
			vkCmdDrawIndexed(cmd, indexCount, b.instanceCount, b.mesh->GetLodIndexOffset(b.lodLevel), 0, 0);
		}
		vkCmdEndRenderPass(cmd);
	}
}
