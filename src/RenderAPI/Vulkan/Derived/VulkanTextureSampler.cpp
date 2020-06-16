#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanTextureSampler.h"
#include "RenderAPI/Vulkan/Vulkan.h"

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

VulkanTextureSampler::VulkanTextureSampler(const TextureSamplerSetup& samplerSetup)
{
    m_imageSampler.Init(&gVulkan.m_logicalDevice, 
        ConvertToVk(samplerSetup.m_uAddressing),
        ConvertToVk(samplerSetup.m_vAddressing),
        samplerSetup.m_interpolate);
}

VulkanTextureSampler::~VulkanTextureSampler()
{
    m_imageSampler.Done();
}
