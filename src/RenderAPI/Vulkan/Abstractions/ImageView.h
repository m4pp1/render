// an ImageView describes the properties of an Image, used in a DescriptorSet

#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"
#include "DeferredDestroy.h"

struct ImageView
{
    void Init(
        VkDevice vkLogicalDevice, VkImage vkImage, 
        VkImageViewType vkImageViewType, VkFormat vkFormat, 
        VkComponentMapping componentMapping, 
        VkImageAspectFlags aspectMask, 
        uint32_t baseMip, uint32_t numMips,
        uint32_t baseLayer, uint32_t numLayers)
    {
        VkImageViewCreateInfo viewInfo = {};
        viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        viewInfo.image = vkImage;
        viewInfo.viewType = vkImageViewType;//VK_IMAGE_VIEW_TYPE_2D;
        viewInfo.format = vkFormat;//VK_FORMAT_R8G8B8A8_UNORM;
        viewInfo.components = componentMapping;

        viewInfo.subresourceRange.aspectMask = aspectMask;
        viewInfo.subresourceRange.baseMipLevel = baseMip;
        viewInfo.subresourceRange.levelCount = numMips;
        viewInfo.subresourceRange.baseArrayLayer = baseLayer;
        viewInfo.subresourceRange.layerCount = numLayers;

        VK_CHECK(vkCreateImageView(vkLogicalDevice, &viewInfo, nullptr, &m_vkImageView));
    }

    void Done(VkDevice vkLogicalDevice)
    {
        DeferredDestroy::Destroy(m_vkImageView);
    }

    VkImageView m_vkImageView;
};
