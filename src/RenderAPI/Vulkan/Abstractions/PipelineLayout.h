#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"
#include "LogicalDevice.h"
#include "DescriptorSetLayout.h"

struct PipelineLayout
{
    void Init(LogicalDevice* logicalDevice, const DescriptorSetLayout** descriptorSetLayouts, const size_t numDescriptorSetLayouts, VkShaderStageFlagBits pushConstantsStageMask, const uint32_t pushConstantsSize)
    {
        std::vector<VkDescriptorSetLayout> setLayouts;
        setLayouts.reserve(numDescriptorSetLayouts);

        for (const DescriptorSetLayout** dsl = descriptorSetLayouts; dsl < descriptorSetLayouts + numDescriptorSetLayouts; ++dsl)
            setLayouts.push_back((*dsl)->m_vkDescriptorSetLayout);

        // pushConstants: these are reset per pass and seem to be for high-frequency (eg. per model) change data
        // we get a guaranteed minimum 128 bytes (so i'd thought fade, but possibly model matrix too)
        std::array<VkPushConstantRange, 1> ranges =
        {
            {
                (VkShaderStageFlags)pushConstantsStageMask, // TODO: why is this cast necessary?
                0,
                pushConstantsSize
            }
        };

        VkPipelineLayoutCreateInfo pipelineLayoutInfo = {};
        pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        pipelineLayoutInfo.setLayoutCount = (uint32_t)setLayouts.size();
        pipelineLayoutInfo.pSetLayouts = setLayouts.data();

        pipelineLayoutInfo.pushConstantRangeCount = (uint32_t)ranges.size();
        pipelineLayoutInfo.pPushConstantRanges = ranges.data();

        VkResult result = vkCreatePipelineLayout(logicalDevice->GetDevice(), &pipelineLayoutInfo, nullptr, &m_vkPipelineLayout);
        assert(result == VK_SUCCESS);

        #ifdef VK_DESCRIPTOR_SET_DEBUG_INFO
        assert(numDescriptorSetLayouts <= MaxLayouts);
        memcpy(m_descriptorSetLayouts, descriptorSetLayouts, sizeof(DescriptorSetLayout*) * numDescriptorSetLayouts);
        m_numDescriptorSetLayouts = numDescriptorSetLayouts;
        #endif
    }

    void Done(LogicalDevice* logicalDevice)
    {
        vkDestroyPipelineLayout(logicalDevice->GetDevice(), m_vkPipelineLayout, nullptr);
    }

    const VkPipelineLayout Get() const { return m_vkPipelineLayout; }

    VkPipelineLayout m_vkPipelineLayout;
    #ifdef VK_DESCRIPTOR_SET_DEBUG_INFO
    static const size_t MaxLayouts = 8;
    const DescriptorSetLayout* m_descriptorSetLayouts[MaxLayouts];
    size_t m_numDescriptorSetLayouts;
    #endif
};