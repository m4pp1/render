// an ImageSampler will be referenced by a DescriptorSet
// it purely defines the sampling details for any Image

#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"

// "Consider a texture that is mapped to geometry with more fragments than texels."
// ^^ best example i've ever seen for distinction between fragments and texels
struct ImageSampler
{
	// additional params to follow, will just stick with defaults for now
	void Init(VkDevice vkLogicalDevice)
	{
		VkSamplerCreateInfo samplerInfo = {};
		samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
		samplerInfo.magFilter = VK_FILTER_LINEAR;	// how to interpolate magnified texels (more fragments than textures), ie. by oversampling (alt: VK_FILTER_NEAREST)
		samplerInfo.minFilter = VK_FILTER_LINEAR;	// how to interpolate minified texels, ie. by undersampling

		samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
		samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
		samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;

		samplerInfo.anisotropyEnable = VK_TRUE;	// enable anisotropic filtering (for when we have more texels than fragments)
		samplerInfo.maxAnisotropy = 16;			// texture samples to compute final colour, lower is faster and worse quality

		samplerInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK; // colour used when sampling past a 'clamp to border'

		samplerInfo.unnormalizedCoordinates = VK_FALSE; // if VK_TRUE, sample using texel coordinates instead of normalized (0..1) range

		samplerInfo.compareEnable = VK_FALSE; // useful in shadow maps
		samplerInfo.compareOp = VK_COMPARE_OP_ALWAYS;

		samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
		samplerInfo.mipLodBias = 0.0f;
		samplerInfo.minLod = 0.0f;
		samplerInfo.maxLod = 0.0f;

		VK_CHECK(vkCreateSampler(vkLogicalDevice, &samplerInfo, nullptr, &m_vkSampler));
	}

	void Done(VkDevice vkLogicalDevice)
	{
		vkDestroySampler(vkLogicalDevice, m_vkSampler, nullptr);
	}

	VkSampler m_vkSampler;
};

