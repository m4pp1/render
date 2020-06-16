#include "stdafx.h"
#include "ImageSampler.h"
#include "LogicalDevice.h"
#include "DeferredDestroy.h"

void ImageSampler::Init(LogicalDevice* logicalDevice, const TextureSamplerSetup& samplerSetup)
{
    VkSamplerCreateInfo samplerInfo = {};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = samplerSetup.m_interpolate ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;  // how to interpolate magnified texels (more fragments than textures), ie. by oversampling (alt: VK_FILTER_NEAREST)
    samplerInfo.minFilter = samplerSetup.m_interpolate ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;  // how to interpolate minified texels, ie. by undersampling

    samplerInfo.addressModeU = ConvertToVk(samplerSetup.m_uAddressing);
    samplerInfo.addressModeV = ConvertToVk(samplerSetup.m_vAddressing);
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;

#if 0 // experimented with disabling, no noticable difference
    if (logicalDevice->GetProperties().m_support.m_samplerAnisotropy)
    {
        samplerInfo.anisotropyEnable = VK_TRUE; // enable anisotropic filtering (for when we have more texels than fragments)
        samplerInfo.maxAnisotropy = 16;         // texture samples to compute final colour, lower is faster and worse quality
    }
    else
#endif
    {
        samplerInfo.anisotropyEnable = VK_FALSE;// enable anisotropic filtering (for when we have more texels than fragments)
        samplerInfo.maxAnisotropy = 16;         // texture samples to compute final colour, lower is faster and worse quality
    }

    samplerInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK; // colour used when sampling past a 'clamp to border'

    samplerInfo.unnormalizedCoordinates = VK_FALSE; // if VK_TRUE, sample using texel coordinates instead of normalized (0..1) range

    samplerInfo.compareEnable = VK_FALSE; // useful in shadow maps
    samplerInfo.compareOp = VK_COMPARE_OP_ALWAYS;

    samplerInfo.mipmapMode = samplerSetup.m_interpolate ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
    samplerInfo.mipLodBias = 0.0f;
    samplerInfo.minLod = 0.0f;
    samplerInfo.maxLod = FLT_MAX;

    VK_CHECK(vkCreateSampler(logicalDevice->GetDevice(), &samplerInfo, nullptr, &m_vkSampler));
}

void ImageSampler::Done()
{
    DeferredDestroy::Destroy(m_vkSampler);//vkDestroySampler(vkLogicalDevice, m_vkSampler, nullptr);
}
