// an ImageSampler will be referenced by a DescriptorSet
// it purely defines the sampling details for any Image

#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"
#include "RenderAPI/Base/Texture/TextureSampler.h" // DEP_TODO: strictly this is an abstraction fail

class LogicalDevice;

// "Consider a texture that is mapped to geometry with more fragments than texels."
// ^^ best example i've ever seen for distinction between fragments and texels
struct ImageSampler
{
    // additional params to follow, will just stick with defaults for now
    void Init(LogicalDevice* logicalDevice, const TextureSamplerSetup& samplerSetup);
    void Done();

    VkSamplerAddressMode ConvertToVk(TextureSamplerSetup::Addressing addressing)
    {
        switch (addressing)
        {
        case TextureSamplerSetup::Addressing::Addressing_Wrap:
            return VK_SAMPLER_ADDRESS_MODE_REPEAT;
        case TextureSamplerSetup::Addressing::Addressing_Clamp:
            return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        case TextureSamplerSetup::Addressing::Addressing_Mirror:
            return VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT;
        case TextureSamplerSetup::Addressing::num_Addressing:
            break;
        }
        assert(false);
        return VK_SAMPLER_ADDRESS_MODE_REPEAT;
    }

    VkSampler m_vkSampler;
};

