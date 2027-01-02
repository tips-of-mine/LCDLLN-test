// METEO.1 — voir WeatherFxPass.h. Même construction que VortexPass (quad généré par le shader).
#include "src/client/render/WeatherFxPass.h"

#include "src/client/render/PipelineCache.h"
#include "src/client/render/PsoKey.h"
#include "src/shared/core/Log.h"

#include <algorithm>
#include <array>
#include <cstring>

namespace engine::render
{
	namespace
	{
		constexpr uint32_t kBindingCount = 4; // profondeur, UBO, abri, particules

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
	}

	bool WeatherFxPass::CreateMapped(VkDevice device, VkPhysicalDevice physicalDevice, VkDeviceSize size,
		VkBufferUsageFlags usage, MappedBuffer& out)
	{
		VkBufferCreateInfo bi{};
		bi.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
		bi.size = size;
		bi.usage = usage;
		bi.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
		if (vkCreateBuffer(device, &bi, nullptr, &out.buffer) != VK_SUCCESS)
		{
			out.buffer = VK_NULL_HANDLE;
			return false;
		}
		VkMemoryRequirements req{};
		vkGetBufferMemoryRequirements(device, out.buffer, &req);
		VkPhysicalDeviceMemoryProperties props{};
		vkGetPhysicalDeviceMemoryProperties(physicalDevice, &props);
		constexpr VkMemoryPropertyFlags kWanted = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
		uint32_t type = UINT32_MAX;
		for (uint32_t i = 0; i < props.memoryTypeCount && type == UINT32_MAX; ++i)
			if ((req.memoryTypeBits & (1u << i)) && (props.memoryTypes[i].propertyFlags & kWanted) == kWanted)
				type = i;
		if (type == UINT32_MAX)
			return false;
		VkMemoryAllocateInfo ai{};
		ai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
		ai.allocationSize = req.size;
		ai.memoryTypeIndex = type;
		if (vkAllocateMemory(device, &ai, nullptr, &out.memory) != VK_SUCCESS)
		{
			out.memory = VK_NULL_HANDLE;
			return false;
		}
		return vkBindBufferMemory(device, out.buffer, out.memory, 0) == VK_SUCCESS
			&& vkMapMemory(device, out.memory, 0, VK_WHOLE_SIZE, 0, &out.mapped) == VK_SUCCESS;
	}

	void WeatherFxPass::DestroyMapped(VkDevice device, MappedBuffer& b)
	{
		if (b.mapped != nullptr) vkUnmapMemory(device, b.memory);
		if (b.buffer != VK_NULL_HANDLE) vkDestroyBuffer(device, b.buffer, nullptr);
		if (b.memory != VK_NULL_HANDLE) vkFreeMemory(device, b.memory, nullptr);
		b = MappedBuffer{};
	}

	bool WeatherFxPass::Init(VkDevice device, VkPhysicalDevice physicalDevice, VkFormat sceneColorHDRFormat,
		const uint32_t* vertSpirv, size_t vertWordCount,
		const uint32_t* fragSpirv, size_t fragWordCount,
		uint32_t maxFrames, VkPipelineCache pipelineCache)
	{
		if (device == VK_NULL_HANDLE || !vertSpirv || !fragSpirv || vertWordCount == 0 || fragWordCount == 0)
		{
			LOG_WARN(Render, "[WeatherFxPass] Init ignorée : shaders absents");
			return false;
		}
		const auto fail = [&](const char* what) {
			LOG_ERROR(Render, "[WeatherFxPass] {} a échoué", what);
			Destroy(device);
			return false;
		};
		const uint32_t frameCount = std::max(maxFrames, 1u);

		// 1. Render pass : couleur gardée, vélocité effacée.
		{
			std::array<VkAttachmentDescription, 2> att{};
			for (VkAttachmentDescription& a : att)
			{
				a.samples = VK_SAMPLE_COUNT_1_BIT;
				a.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
				a.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
				a.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
				a.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
				a.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
			}
			att[0].format = sceneColorHDRFormat;
			att[0].loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
			att[1].format = kVelocityFormat;
			att[1].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
			const VkAttachmentReference refs[2] = { { 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL }, { 1, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL } };
			VkSubpassDescription subpass{};
			subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
			subpass.colorAttachmentCount = 2;
			subpass.pColorAttachments = refs;
			VkSubpassDependency dep{};
			dep.srcSubpass = VK_SUBPASS_EXTERNAL;
			dep.dstSubpass = 0;
			dep.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT;
			dep.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_TRANSFER_WRITE_BIT;
			dep.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
			dep.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_READ_BIT;
			VkRenderPassCreateInfo ri{};
			ri.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
			ri.attachmentCount = 2;
			ri.pAttachments = att.data();
			ri.subpassCount = 1;
			ri.pSubpasses = &subpass;
			ri.dependencyCount = 1;
			ri.pDependencies = &dep;
			if (vkCreateRenderPass(device, &ri, nullptr, &m_renderPass) != VK_SUCCESS)
				return fail("vkCreateRenderPass");
		}

		// 2. Tampons et descripteurs, un jeu par image en vol.
		{
			const VkDescriptorType types[kBindingCount] = { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
				VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER };
			std::array<VkDescriptorSetLayoutBinding, kBindingCount> b{};
			for (uint32_t i = 0; i < kBindingCount; ++i)
			{
				b[i].binding = i;
				b[i].descriptorType = types[i];
				b[i].descriptorCount = 1;
				b[i].stageFlags = i == 0 ? VK_SHADER_STAGE_FRAGMENT_BIT
					: i == 3 ? VK_SHADER_STAGE_VERTEX_BIT // particules
					: (VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT);
			}
			VkDescriptorSetLayoutCreateInfo li{};
			li.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
			li.bindingCount = kBindingCount;
			li.pBindings = b.data();
			if (vkCreateDescriptorSetLayout(device, &li, nullptr, &m_setLayout) != VK_SUCCESS)
				return fail("vkCreateDescriptorSetLayout");
			const VkDescriptorPoolSize sizes[3] = { { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, frameCount },
				{ VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, frameCount }, { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, frameCount * 2u } };
			VkDescriptorPoolCreateInfo pi{};
			pi.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
			pi.poolSizeCount = 3;
			pi.pPoolSizes = sizes;
			pi.maxSets = frameCount;
			if (vkCreateDescriptorPool(device, &pi, nullptr, &m_descriptorPool) != VK_SUCCESS)
				return fail("vkCreateDescriptorPool");

			m_frames.resize(frameCount);
			for (FrameData& f : m_frames)
			{
				constexpr VkDeviceSize kShelterBytes = sizeof(float) * WeatherShelter::kSize * WeatherShelter::kSize;
				constexpr VkDeviceSize kParticleBytes = sizeof(ParticleInstanceGpu) * ParticleSystem::kMaxParticles;
				if (!CreateMapped(device, physicalDevice, sizeof(WeatherFxUbo), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, f.ubo)
					|| !CreateMapped(device, physicalDevice, kShelterBytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, f.shelter)
					|| !CreateMapped(device, physicalDevice, kParticleBytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, f.particles))
					return fail("création des tampons");
				VkDescriptorSetAllocateInfo ai{};
				ai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
				ai.descriptorPool = m_descriptorPool;
				ai.descriptorSetCount = 1;
				ai.pSetLayouts = &m_setLayout;
				if (vkAllocateDescriptorSets(device, &ai, &f.set) != VK_SUCCESS)
					return fail("vkAllocateDescriptorSets");
				const VkDescriptorBufferInfo infos[3] = { { f.ubo.buffer, 0, VK_WHOLE_SIZE }, { f.shelter.buffer, 0, VK_WHOLE_SIZE },
					{ f.particles.buffer, 0, VK_WHOLE_SIZE } };
				std::array<VkWriteDescriptorSet, 3> w{};
				for (uint32_t i = 0; i < 3; ++i)
				{
					w[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
					w[i].dstSet = f.set;
					w[i].dstBinding = i + 1;
					w[i].descriptorCount = 1;
					w[i].descriptorType = types[i + 1];
					w[i].pBufferInfo = &infos[i];
				}
				vkUpdateDescriptorSets(device, 3, w.data(), 0, nullptr);
			}
		}

		// 3. Échantillonneur de la profondeur.
		{
			VkSamplerCreateInfo si{};
			si.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
			si.magFilter = VK_FILTER_NEAREST;
			si.minFilter = VK_FILTER_NEAREST;
			si.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
			si.addressModeU = si.addressModeV = si.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
			if (vkCreateSampler(device, &si, nullptr, &m_depthSampler) != VK_SUCCESS)
				return fail("vkCreateSampler");
		}

		// 4. Pipeline.
		{
			VkPushConstantRange pc{};
			pc.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
			pc.size = sizeof(uint32_t);
			VkPipelineLayoutCreateInfo li{};
			li.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
			li.setLayoutCount = 1;
			li.pSetLayouts = &m_setLayout;
			li.pushConstantRangeCount = 1;
			li.pPushConstantRanges = &pc;
			if (vkCreatePipelineLayout(device, &li, nullptr, &m_pipelineLayout) != VK_SUCCESS)
				return fail("vkCreatePipelineLayout");

			const VkShaderModule vert = CreateShaderModule(device, vertSpirv, vertWordCount);
			const VkShaderModule frag = CreateShaderModule(device, fragSpirv, fragWordCount);
			VkPipelineShaderStageCreateInfo stages[2]{};
			stages[0].sType = stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
			stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
			stages[0].module = vert;
			stages[0].pName = "main";
			stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
			stages[1].module = frag;
			stages[1].pName = "main";
			VkPipelineVertexInputStateCreateInfo vi{};
			vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
			VkPipelineInputAssemblyStateCreateInfo ia{};
			ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
			ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
			VkPipelineViewportStateCreateInfo vp{};
			vp.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
			vp.viewportCount = 1;
			vp.scissorCount = 1;
			VkPipelineRasterizationStateCreateInfo rs{};
			rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
			rs.polygonMode = VK_POLYGON_MODE_FILL;
			rs.cullMode = VK_CULL_MODE_NONE; // quads tournés vers la caméra
			rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
			rs.lineWidth = 1.0f;
			VkPipelineMultisampleStateCreateInfo ms{};
			ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
			ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
			VkPipelineDepthStencilStateCreateInfo ds{};
			ds.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
			ds.depthCompareOp = VK_COMPARE_OP_ALWAYS; // test fait dans le shader
			// Même mélange prémultiplié pour les deux cibles : la fonction « independentBlend »
			// n'est pas demandée au pilote. Vélocité : alpha 1 remplace, alpha 0 garde.
			VkPipelineColorBlendAttachmentState blend{};
			blend.blendEnable = VK_TRUE;
			blend.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
			blend.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
			blend.colorBlendOp = VK_BLEND_OP_ADD;
			blend.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
			blend.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
			blend.alphaBlendOp = VK_BLEND_OP_ADD;
			blend.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
			const VkPipelineColorBlendAttachmentState blends[2] = { blend, blend };
			VkPipelineColorBlendStateCreateInfo cb{};
			cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
			cb.attachmentCount = 2;
			cb.pAttachments = blends;
			const VkDynamicState dynStates[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
			VkPipelineDynamicStateCreateInfo dyn{};
			dyn.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
			dyn.dynamicStateCount = 2;
			dyn.pDynamicStates = dynStates;
			VkGraphicsPipelineCreateInfo pi{};
			pi.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
			pi.stageCount = 2;
			pi.pStages = stages;
			pi.pVertexInputState = &vi;
			pi.pInputAssemblyState = &ia;
			pi.pViewportState = &vp;
			pi.pRasterizationState = &rs;
			pi.pMultisampleState = &ms;
			pi.pDepthStencilState = &ds;
			pi.pColorBlendState = &cb;
			pi.pDynamicState = &dyn;
			pi.layout = m_pipelineLayout;
			pi.renderPass = m_renderPass;
			VkResult result = VK_ERROR_INITIALIZATION_FAILED;
			if (vert != VK_NULL_HANDLE && frag != VK_NULL_HANDLE)
			{
				AssertPipelineCreationAllowed();
				PipelineCache::RegisterWarmupKey(HashGraphicsPsoKey(m_renderPass, 0, m_pipelineLayout, sceneColorHDRFormat, VK_FORMAT_UNDEFINED));
				result = vkCreateGraphicsPipelines(device, pipelineCache, 1, &pi, nullptr, &m_pipeline);
			}
			if (vert != VK_NULL_HANDLE) vkDestroyShaderModule(device, vert, nullptr);
			if (frag != VK_NULL_HANDLE) vkDestroyShaderModule(device, frag, nullptr);
			if (result != VK_SUCCESS)
			{
				m_pipeline = VK_NULL_HANDLE;
				return fail("vkCreateGraphicsPipelines");
			}
		}
		LOG_INFO(Render, "[WeatherFxPass] Init OK (maxFrames={})", frameCount);
		return true;
	}

	void WeatherFxPass::Destroy(VkDevice device)
	{
		if (device == VK_NULL_HANDLE)
			return;
		InvalidateFramebufferCache(device);
		if (m_pipeline != VK_NULL_HANDLE) vkDestroyPipeline(device, m_pipeline, nullptr);
		if (m_pipelineLayout != VK_NULL_HANDLE) vkDestroyPipelineLayout(device, m_pipelineLayout, nullptr);
		if (m_descriptorPool != VK_NULL_HANDLE) vkDestroyDescriptorPool(device, m_descriptorPool, nullptr);
		if (m_setLayout != VK_NULL_HANDLE) vkDestroyDescriptorSetLayout(device, m_setLayout, nullptr);
		if (m_depthSampler != VK_NULL_HANDLE) vkDestroySampler(device, m_depthSampler, nullptr);
		if (m_renderPass != VK_NULL_HANDLE) vkDestroyRenderPass(device, m_renderPass, nullptr);
		for (FrameData& f : m_frames)
		{
			DestroyMapped(device, f.ubo);
			DestroyMapped(device, f.shelter);
			DestroyMapped(device, f.particles);
		}
		m_frames.clear();
		m_pipeline = VK_NULL_HANDLE;
		m_pipelineLayout = VK_NULL_HANDLE;
		m_descriptorPool = VK_NULL_HANDLE;
		m_setLayout = VK_NULL_HANDLE;
		m_depthSampler = VK_NULL_HANDLE;
		m_renderPass = VK_NULL_HANDLE;
	}

	void WeatherFxPass::InvalidateFramebufferCache(VkDevice device)
	{
		if (device == VK_NULL_HANDLE)
			return;
		for (auto& [key, fb] : m_framebufferCache)
			if (fb != VK_NULL_HANDLE)
				vkDestroyFramebuffer(device, fb, nullptr);
		m_framebufferCache.clear();
	}

	void WeatherFxPass::Record(VkDevice device, VkCommandBuffer cmd, Registry& registry, VkExtent2D extent,
		ResourceId idSceneDepth, ResourceId idSceneColorOut, ResourceId idFxVelocity,
		WeatherFxUbo ubo, const WeatherFxCounts& counts, const WeatherShelter& shelter,
		const std::vector<ParticleInstanceGpu>& particles, uint32_t frameIndex)
	{
		if (!IsValid() || frameIndex >= m_frames.size() || extent.width == 0 || extent.height == 0)
			return;
		const VkImageView colorView = registry.getImageView(idSceneColorOut);
		const VkImageView velocityView = registry.getImageView(idFxVelocity);
		const VkImageView depthView = registry.getImageView(idSceneDepth);
		if (colorView == VK_NULL_HANDLE || velocityView == VK_NULL_HANDLE || depthView == VK_NULL_HANDLE)
			return;

		const FramebufferKey key{ colorView, velocityView, extent.width, extent.height };
		VkFramebuffer& fb = m_framebufferCache[key];
		if (fb == VK_NULL_HANDLE)
		{
			const VkImageView views[2] = { colorView, velocityView };
			VkFramebufferCreateInfo fi{};
			fi.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
			fi.renderPass = m_renderPass;
			fi.attachmentCount = 2;
			fi.pAttachments = views;
			fi.width = extent.width;
			fi.height = extent.height;
			fi.layers = 1;
			if (vkCreateFramebuffer(device, &fi, nullptr, &fb) != VK_SUCCESS)
			{
				fb = VK_NULL_HANDLE;
				LOG_WARN(Render, "[WeatherFxPass] vkCreateFramebuffer a échoué");
				return;
			}
		}

		const auto instances = [](uint32_t full, float amount) {
			return static_cast<uint32_t>(static_cast<float>(full) * std::clamp(amount, 0.0f, 1.0f));
		};
		// Ordre : du plus diffus au plus net, particules de combat en dernier.
		const uint32_t particleCount = static_cast<uint32_t>(std::min<size_t>(particles.size(), ParticleSystem::kMaxParticles));
		// METEO.4 : voile plein écran (brume du lac, bourrasques de sable), un seul quad.
		const uint32_t air = ubo.lake[3] > 0.003f || ubo.amounts[2] > 0.003f ? 1u : 0u;
		const uint32_t draws[6] = { instances(counts.rain, ubo.amounts[0]), instances(counts.snow, ubo.amounts[1]),
			instances(counts.sand, ubo.amounts[2]), instances(counts.splash, ubo.amounts[3]), particleCount, air };
		const bool anything = draws[0] + draws[1] + draws[2] + draws[3] + draws[4] + draws[5] > 0u;

		FrameData& frame = m_frames[frameIndex];
		if (anything)
		{
			ubo.cameraRight[3] = 1.0f / static_cast<float>(extent.width);
			ubo.cameraUp[3] = 1.0f / static_cast<float>(extent.height);
			ubo.shelterOrigin[0] = shelter.OriginX();
			ubo.shelterOrigin[1] = shelter.OriginZ();
			ubo.shelterOrigin[2] = WeatherShelter::kCellM;
			ubo.shelterOrigin[3] = static_cast<float>(WeatherShelter::kSize);
			std::memcpy(frame.ubo.mapped, &ubo, sizeof(ubo));
			std::memcpy(frame.shelter.mapped, shelter.Heights().data(), sizeof(float) * shelter.Heights().size());
			if (particleCount > 0u)
				std::memcpy(frame.particles.mapped, particles.data(), sizeof(ParticleInstanceGpu) * particleCount);
			const VkDescriptorImageInfo image{ m_depthSampler, depthView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
			VkWriteDescriptorSet w{};
			w.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
			w.dstSet = frame.set;
			w.dstBinding = 0;
			w.descriptorCount = 1;
			w.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
			w.pImageInfo = &image;
			vkUpdateDescriptorSets(device, 1, &w, 0, nullptr);
		}

		VkClearValue clears[2]{}; // [0] ignorée (LOAD), [1] = aucune vélocité
		VkRenderPassBeginInfo rpb{};
		rpb.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
		rpb.renderPass = m_renderPass;
		rpb.framebuffer = fb;
		rpb.renderArea.extent = extent;
		rpb.clearValueCount = 2;
		rpb.pClearValues = clears;
		vkCmdBeginRenderPass(cmd, &rpb, VK_SUBPASS_CONTENTS_INLINE);
		if (anything)
		{
			const VkViewport viewport{ 0.0f, 0.0f, static_cast<float>(extent.width), static_cast<float>(extent.height), 0.0f, 1.0f };
			vkCmdSetViewport(cmd, 0, 1, &viewport);
			const VkRect2D scissor{ { 0, 0 }, extent };
			vkCmdSetScissor(cmd, 0, 1, &scissor);
			vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipeline);
			vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipelineLayout, 0, 1, &frame.set, 0, nullptr);
			for (const uint32_t mode : { 5u, 2u, 3u, 0u, 1u, 4u })
			{
				if (draws[mode] == 0u)
					continue;
				vkCmdPushConstants(cmd, m_pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(mode), &mode);
				vkCmdDraw(cmd, 6, draws[mode], 0, 0);
			}
		}
		vkCmdEndRenderPass(cmd);
	}
}
