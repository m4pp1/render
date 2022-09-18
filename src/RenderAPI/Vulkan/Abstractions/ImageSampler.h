// an ImageSampler will be referenced by a DescriptorSet
// it purely defines the sampling details for any Image

#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"

class LogicalDevice;

// "Consider a texture that is mapped to geometry with more fragments than texels."
// ^^ best example i've ever seen for distinction between fragments and texels
struct ImageSampler
{
    // additional params to follow, will just stick with defaults for now
    void Init(LogicalDevice* logicalDevice, 
        VkSamplerAddressMode uAddressing,
        VkSamplerAddressMode vAddressing,
        const bool interpolate,
        const VkBorderColor borderColor);
    void Done();

    VkSampler m_vkSampler;
};

