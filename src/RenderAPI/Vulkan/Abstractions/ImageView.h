// an ImageView describes the properties of an Image, used in a DescriptorSet

#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"

struct ImageView
{
	void Init(VkDevice vkLogicalDevice, VkImage vkImage, VkImageViewType vkImageViewType, VkFormat vkFormat, VkImageAspectFlags aspectMask, uint32_t layerCount, uint32_t mipLevels)
	{
		VkImageViewCreateInfo viewInfo = {};
		viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
		viewInfo.image = vkImage;
		viewInfo.viewType = vkImageViewType;//VK_IMAGE_VIEW_TYPE_2D;
		viewInfo.format = vkFormat;//VK_FORMAT_R8G8B8A8_UNORM;

		viewInfo.components.r = VK_COMPONENT_SWIZZLE_IDENTITY;
		viewInfo.components.g = VK_COMPONENT_SWIZZLE_IDENTITY;
		viewInfo.components.b = VK_COMPONENT_SWIZZLE_IDENTITY;
		viewInfo.components.a = VK_COMPONENT_SWIZZLE_IDENTITY;

		viewInfo.subresourceRange.aspectMask = aspectMask;
		viewInfo.subresourceRange.baseMipLevel = 0;
		viewInfo.subresourceRange.levelCount = mipLevels;
		viewInfo.subresourceRange.baseArrayLayer = 0;
		viewInfo.subresourceRange.layerCount = layerCount; // 2 for stereo

		VK_CHECK(vkCreateImageView(vkLogicalDevice, &viewInfo, nullptr, &m_vkImageView));
	}

	void Done(VkDevice vkLogicalDevice)
	{
		vkDestroyImageView(vkLogicalDevice, m_vkImageView, nullptr);
	}

	VkImageView m_vkImageView;
};
