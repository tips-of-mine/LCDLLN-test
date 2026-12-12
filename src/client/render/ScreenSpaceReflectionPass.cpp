// src/client/render/ScreenSpaceReflectionPass.cpp — reflets en espace écran (rendu naturel,
// 12/12/2026). Voir ScreenSpaceReflectionPass.h. Structure calquée sur VortexPass.
#include "src/client/render/ScreenSpaceReflectionPass.h"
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

		/// 0 scène, 1 profondeur, 2-4 GBuffer A/B/C, 5 cubemap préfiltrée, 6 LUT BRDF.
		constexpr uint32_t kBindingCount = 7;
	} // namespace

	bool ScreenSpaceReflectionPass::Init(VkDevice device, VkFormat sceneColorHDRFormat,
		const uint32_t* vertSpirv, size_t vertWordCount,
		const uint32_t* fragSpirv, size_t fragWordCount,
		uint32_t maxFrames,
		VkPipelineCache pipelineCache)
	{
		if (device == VK_NULL_HANDLE || !vertSpirv || !fragSpirv || vertWordCount == 0 || fragWordCount == 0)
		{
			LOG_WARN(Render, "[SsrPass] Init ignorée : shaders absents");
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
				LOG_ERROR(Render, "[SsrPass] vkCreateRenderPass a échoué");
				Destroy(device); return false;
			}
		}

		// 2. Set 0 : scène, profondeur, GBuffer A/B/C, IBL préfiltré, LUT BRDF ; un jeu par frame.
		{
			VkDescriptorSetLayoutBinding b[kBindingCount]{};
			for (uint32_t i = 0; i < kBindingCount; ++i)
			{
				b[i].binding         = i;
				b[i].descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
				b[i].descriptorCount = 1;
				b[i].stageFlags      = VK_SHADER_STAGE_FRAGMENT_BIT;
			}
			VkDescriptorSetLayoutCreateInfo li{};
			li.sType        = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
			li.bindingCount = kBindingCount;
			li.pBindings    = b;
			if (vkCreateDescriptorSetLayout(device, &li, nullptr, &m_setLayout) != VK_SUCCESS)
			{
				LOG_ERROR(Render, "[SsrPass] vkCreateDescriptorSetLayout a échoué");
				Destroy(device); return false;
			}
			VkDescriptorPoolSize size{ VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, kBindingCount * m_maxFrames };
			VkDescriptorPoolCreateInfo pi{};
			pi.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
			pi.poolSizeCount = 1;
			pi.pPoolSizes    = &size;
			pi.maxSets       = m_maxFrames;
			if (vkCreateDescriptorPool(device, &pi, nullptr, &m_descriptorPool) != VK_SUCCESS)
			{
				LOG_ERROR(Render, "[SsrPass] vkCreateDescriptorPool a échoué");
				Destroy(device); return false;
			}
			std::vector<VkDescriptorSetLayout> layouts(m_maxFrames, m_setLayout);
			VkDescriptorSetAllocateInfo ai{};
			ai.sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
			ai.descriptorPool     = m_descriptorPool;
			ai.descriptorSetCount = m_maxFrames;
			ai.pSetLayouts        = layouts.data();
			m_sets.assign(m_maxFrames, VK_NULL_HANDLE);
			if (vkAllocateDescriptorSets(device, &ai, m_sets.data()) != VK_SUCCESS)
			{
				LOG_ERROR(Render, "[SsrPass] vkAllocateDescriptorSets a échoué");
				Destroy(device); return false;
			}
		}

		m_linearSampler  = CreateClampSampler(device, VK_FILTER_LINEAR);
		m_nearestSampler = CreateClampSampler(device, VK_FILTER_NEAREST);
		if (m_linearSampler == VK_NULL_HANDLE || m_nearestSampler == VK_NULL_HANDLE)
		{
			LOG_ERROR(Render, "[SsrPass] vkCreateSampler a échoué");
			Destroy(device); return false;
		}

		// 3. Pipeline layout : set 0 ; 112 o de push constants (vertex + fragment).
		{
			VkPushConstantRange pc{};
			pc.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
			pc.size       = static_cast<uint32_t>(sizeof(SsrPushConstants));
			VkPipelineLayoutCreateInfo li{};
			li.sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
			li.setLayoutCount         = 1;
			li.pSetLayouts            = &m_setLayout;
			li.pushConstantRangeCount = 1;
			li.pPushConstantRanges    = &pc;
			if (vkCreatePipelineLayout(device, &li, nullptr, &m_pipelineLayout) != VK_SUCCESS)
			{
				LOG_ERROR(Render, "[SsrPass] vkCreatePipelineLayout a échoué");
				Destroy(device); return false;
			}
		}

		// 4. Pipeline : triangle plein écran généré dans le shader, sans profondeur, mélange
		//    ADDITIF (ONE, ONE) : le shader écrit une correction signée (cible flottante, pas
		//    de saturation à 0) ; l'alpha de la cible est conservé.
		{
			VkShaderModule vertMod = CreateShaderModule(device, vertSpirv, vertWordCount);
			VkShaderModule fragMod = CreateShaderModule(device, fragSpirv, fragWordCount);
			if (vertMod == VK_NULL_HANDLE || fragMod == VK_NULL_HANDLE)
			{
				LOG_ERROR(Render, "[SsrPass] création des modules de shader impossible");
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
			blend.blendEnable         = VK_TRUE;
			blend.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
			blend.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
			blend.colorBlendOp        = VK_BLEND_OP_ADD;
			blend.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
			blend.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
			blend.alphaBlendOp        = VK_BLEND_OP_ADD;
			blend.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT
				| VK_COLOR_COMPONENT_B_BIT;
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
				LOG_ERROR(Render, "[SsrPass] vkCreateGraphicsPipelines a échoué : {}", static_cast<int>(r));
				m_pipeline = VK_NULL_HANDLE;
				Destroy(device); return false;
			}
		}

		LOG_INFO(Render, "[SsrPass] Init OK (maxFrames={})", m_maxFrames);
		return true;
	}

	void ScreenSpaceReflectionPass::Destroy(VkDevice device)
	{
		if (device == VK_NULL_HANDLE) return;
		InvalidateFramebufferCache(device);
		if (m_pipeline != VK_NULL_HANDLE) { vkDestroyPipeline(device, m_pipeline, nullptr); m_pipeline = VK_NULL_HANDLE; }
		if (m_pipelineLayout != VK_NULL_HANDLE) { vkDestroyPipelineLayout(device, m_pipelineLayout, nullptr); m_pipelineLayout = VK_NULL_HANDLE; }
		if (m_descriptorPool != VK_NULL_HANDLE) { vkDestroyDescriptorPool(device, m_descriptorPool, nullptr); m_descriptorPool = VK_NULL_HANDLE; }
		m_sets.clear();
		if (m_setLayout != VK_NULL_HANDLE) { vkDestroyDescriptorSetLayout(device, m_setLayout, nullptr); m_setLayout = VK_NULL_HANDLE; }
		if (m_linearSampler != VK_NULL_HANDLE) { vkDestroySampler(device, m_linearSampler, nullptr); m_linearSampler = VK_NULL_HANDLE; }
		if (m_nearestSampler != VK_NULL_HANDLE) { vkDestroySampler(device, m_nearestSampler, nullptr); m_nearestSampler = VK_NULL_HANDLE; }
		if (m_renderPass != VK_NULL_HANDLE) { vkDestroyRenderPass(device, m_renderPass, nullptr); m_renderPass = VK_NULL_HANDLE; }
	}

	void ScreenSpaceReflectionPass::InvalidateFramebufferCache(VkDevice device)
	{
		if (device == VK_NULL_HANDLE) return;
		for (auto& kv : m_framebufferCache)
			if (kv.second != VK_NULL_HANDLE)
				vkDestroyFramebuffer(device, kv.second, nullptr);
		m_framebufferCache.clear();
	}

	void ScreenSpaceReflectionPass::Record(VkDevice device, VkCommandBuffer cmd, Registry& registry, VkExtent2D extent,
		const SsrInputs& in, SsrPushConstants pc, uint32_t frameIndex)
	{
		if (!IsValid() || frameIndex >= m_maxFrames || extent.width == 0 || extent.height == 0) return;
		if (in.prefilterView == VK_NULL_HANDLE || in.prefilterSampler == VK_NULL_HANDLE
			|| in.brdfLutView == VK_NULL_HANDLE || in.brdfLutSampler == VK_NULL_HANDLE) return;

		const VkImageView outView   = registry.getImageView(in.output);
		const VkImageView colorView = registry.getImageView(in.sceneColor);
		const VkImageView depthView = registry.getImageView(in.depth);
		const VkImageView aView     = registry.getImageView(in.gbufferA);
		const VkImageView bView     = registry.getImageView(in.gbufferB);
		const VkImageView cView     = registry.getImageView(in.gbufferC);
		if (outView == VK_NULL_HANDLE || colorView == VK_NULL_HANDLE || depthView == VK_NULL_HANDLE
			|| aView == VK_NULL_HANDLE || bView == VK_NULL_HANDLE || cView == VK_NULL_HANDLE) return;

		{
			VkDescriptorImageInfo info[kBindingCount]{};
			info[0] = { m_linearSampler,      colorView,        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
			info[1] = { m_nearestSampler,     depthView,        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
			info[2] = { m_nearestSampler,     aView,            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
			info[3] = { m_nearestSampler,     bView,            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
			info[4] = { m_nearestSampler,     cView,            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
			info[5] = { in.prefilterSampler,  in.prefilterView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
			info[6] = { in.brdfLutSampler,    in.brdfLutView,   VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
			VkWriteDescriptorSet writes[kBindingCount]{};
			for (uint32_t i = 0; i < kBindingCount; ++i)
			{
				writes[i].sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
				writes[i].dstSet          = m_sets[frameIndex];
				writes[i].dstBinding      = i;
				writes[i].descriptorCount = 1;
				writes[i].descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
				writes[i].pImageInfo      = &info[i];
			}
			vkUpdateDescriptorSets(device, kBindingCount, writes, 0, nullptr);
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
				LOG_WARN(Render, "[SsrPass] vkCreateFramebuffer a échoué");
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
		vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipelineLayout, 0, 1, &m_sets[frameIndex], 0, nullptr);
		pc.screen[0] = 1.0f / static_cast<float>(extent.width);
		pc.screen[1] = 1.0f / static_cast<float>(extent.height);
		pc.screen[2] = static_cast<float>(extent.width);
		pc.screen[3] = static_cast<float>(extent.height);
		vkCmdPushConstants(cmd, m_pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0,
			sizeof(SsrPushConstants), &pc);
		vkCmdDraw(cmd, 3, 1, 0, 0);
		vkCmdEndRenderPass(cmd);
	}
}
