// DescriptorSetLayout: UBO and shader use.per - binding is : type(ubo / sampler), stage(vert / frag)
// needed to create DescriptorSet or PipelineLayout

#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"
#include "VulkanDebug.h"
#include "LogicalDevice.h"

struct DescriptorSetLayout
{
    struct Bindings
    {
        std::vector<VkDescriptorSetLayoutBinding> m_bindings;

        void AddUniformBuffers(int bindingIndex, int count, VkShaderStageFlagBits stage, bool dynamic)
        {
            AddGenericBuffers(bindingIndex, count, stage, dynamic ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC : VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER);
        }

        void AddStorageBuffers(int bindingIndex, int count, VkShaderStageFlagBits stage, bool dynamic)
        {
            AddGenericBuffers(bindingIndex, count, stage, dynamic ? VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER);
        }

        void AddCombinedImageSamplerLayouts(int bindingIndex, int count, VkShaderStageFlagBits stage) // TODO: should this have "layouts" in the name?
        {
            AddGenericSampler(bindingIndex, count, stage, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER);
        }

        void AddImage(int bindingIndex, int count, VkShaderStageFlagBits stage)
        {
            AddGenericSampler(bindingIndex, count, stage, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE);
        }

        void AddSampler(int bindingIndex, int count, VkShaderStageFlagBits stage)
        {
            AddGenericSampler(bindingIndex, count, stage, VK_DESCRIPTOR_TYPE_SAMPLER);
        }

    private:
        void AddGenericBuffers(int bindingIndex, int count, VkShaderStageFlagBits stage, VkDescriptorType vkDescriptorType)
        {
            VkDescriptorSetLayoutBinding uboLayoutBinding = {};
            uboLayoutBinding.binding = bindingIndex;
            uboLayoutBinding.descriptorType = vkDescriptorType;
            uboLayoutBinding.descriptorCount = count;
            uboLayoutBinding.stageFlags = stage;
            uboLayoutBinding.pImmutableSamplers = nullptr;
            m_bindings.push_back(uboLayoutBinding);
        }

        void AddGenericSampler(int bindingIndex, int count, VkShaderStageFlagBits stage, VkDescriptorType type)
        {
            VkDescriptorSetLayoutBinding samplerLayoutBinding = {};
            samplerLayoutBinding.binding = bindingIndex;
            samplerLayoutBinding.descriptorCount = count; // a descriptor can be an array
            samplerLayoutBinding.descriptorType = type;
            samplerLayoutBinding.pImmutableSamplers = nullptr; // i don't support immutable samplers yet (sampler with a descriptor baked into the layout)
            samplerLayoutBinding.stageFlags = stage;
            m_bindings.push_back(samplerLayoutBinding);
        }
    };

    void Init(LogicalDevice* logicalDevice, const Bindings& bindings, const char* name)
    {
        VkDescriptorSetLayoutCreateInfo layoutInfo = {};
        layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        layoutInfo.bindingCount = static_cast<uint32_t>(bindings.m_bindings.size());
        layoutInfo.pBindings = bindings.m_bindings.data();

        VK_CHECK(vkCreateDescriptorSetLayout(logicalDevice->GetDevice(), &layoutInfo, nullptr, &m_vkDescriptorSetLayout));

        #ifdef VK_DESCRIPTOR_SET_DEBUG_INFO
        m_bindings = bindings;
        #endif

        VulkanDebug::SetObjectName(VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT, (uint64_t)m_vkDescriptorSetLayout, name);
    }

    void Done(VkDevice vkLogicalDevice)
    {
        vkDestroyDescriptorSetLayout(vkLogicalDevice, m_vkDescriptorSetLayout, nullptr);
    }

    VkDescriptorSetLayout Get() const { return m_vkDescriptorSetLayout; }

    VkDescriptorSetLayout m_vkDescriptorSetLayout;
    #ifdef VK_DESCRIPTOR_SET_DEBUG_INFO
    Bindings m_bindings;
    #endif
};
