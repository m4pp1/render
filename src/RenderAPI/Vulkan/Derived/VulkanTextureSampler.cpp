#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanTextureSampler.h"
#include "RenderAPI/Vulkan/Vulkan.h"

VulkanTextureSampler::VulkanTextureSampler(const TextureSamplerSetup& samplerSetup, const size_t mipLevels)
{
    m_imageSampler.Init(gVulkan.GetVkDevice(), samplerSetup, mipLevels);
}

VulkanTextureSampler::~VulkanTextureSampler()
{
    m_imageSampler.Done(gVulkan.GetVkDevice());
}
