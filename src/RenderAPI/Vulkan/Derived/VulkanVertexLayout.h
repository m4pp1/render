#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Vulkan/Vulkan.h"

class VulkanVertexLayout
{
public:
    VulkanVertexLayout(const VertexLayoutSetup& setup);

    static const char* GetName(uint32_t vulkanLocation, uint32_t& index);

    std::vector<VkVertexInputAttributeDescription> m_inputAttributeDescriptions;
    VkVertexInputBindingDescription m_inputBindingDescription;
    VkPipelineVertexInputStateCreateInfo m_createInfo;
    uint32_t m_structSize;
};