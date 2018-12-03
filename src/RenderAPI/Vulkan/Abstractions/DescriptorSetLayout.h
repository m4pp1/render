// DescriptorSetLayout: UBO and shader use.per - binding is : type(ubo / sampler), stage(vert / frag)
// needed to create DescriptorSet or PipelineLayout

#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"

struct DescriptorSetLayout
{
	struct Bindings
	{
		std::vector<VkDescriptorSetLayoutBinding> m_bindings;

		void AddUniformBuffers(int bindingIndex, int count, VkShaderStageFlagBits stage, bool dynamic)
		{
			VkDescriptorSetLayoutBinding uboLayoutBinding = {};
			uboLayoutBinding.binding = bindingIndex;
			uboLayoutBinding.descriptorType = dynamic ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC : VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
			uboLayoutBinding.descriptorCount = count;
			uboLayoutBinding.stageFlags = stage;
			uboLayoutBinding.pImmutableSamplers = nullptr; // Optional TODO: revisit when we're texturing
			m_bindings.push_back(uboLayoutBinding);
		}

		void AddSamplerLayouts(int bindingIndex, int count, VkShaderStageFlagBits stage)
		{
			VkDescriptorSetLayoutBinding samplerLayoutBinding = {};
			samplerLayoutBinding.binding = bindingIndex;
			samplerLayoutBinding.descriptorCount = count;
			samplerLayoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
			samplerLayoutBinding.pImmutableSamplers = nullptr;
			samplerLayoutBinding.stageFlags = stage;
			m_bindings.push_back(samplerLayoutBinding);
		}
	};

	void Init(VkDevice vkLogicalDevice, const Bindings& bindings)
	{
		VkDescriptorSetLayoutCreateInfo layoutInfo = {};
		layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
		layoutInfo.bindingCount = static_cast<uint32_t>(bindings.m_bindings.size());
		layoutInfo.pBindings = bindings.m_bindings.data();

		VK_CHECK(vkCreateDescriptorSetLayout(vkLogicalDevice, &layoutInfo, nullptr, &m_vkDescriptorSetLayout));
	}

	void Done(VkDevice vkLogicalDevice)
	{
		vkDestroyDescriptorSetLayout(vkLogicalDevice, m_vkDescriptorSetLayout, nullptr);
	}

	VkDescriptorSetLayout Get() const { return m_vkDescriptorSetLayout; }

	VkDescriptorSetLayout m_vkDescriptorSetLayout;
};
