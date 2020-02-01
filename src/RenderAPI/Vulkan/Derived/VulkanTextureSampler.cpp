#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanTextureSampler.h"
#include "RenderAPI/Vulkan/Vulkan.h"

VulkanTextureSampler::VulkanTextureSampler(const TextureSamplerSetup& samplerSetup)
{
    m_imageSampler.Init(gVulkan.GetVkDevice(), samplerSetup);
}

VulkanTextureSampler::~VulkanTextureSampler()
{
    m_imageSampler.Done(gVulkan.GetVkDevice());
}
