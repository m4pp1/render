#pragma once
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/Texture/TextureSetup.h"
#include "RenderAPI/Base/Texture/TextureSampler.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/Image.h"
#include "RenderAPI/Vulkan/Abstractions/ImageSampler.h"

class VulkanTexture : public Texture
{
public:
	VulkanTexture(const Image& image, const std::string& name, UINT width, UINT height, Type type, int layerCount)
		: Texture(name, width, height, type)
		, m_image(image)
	{
        VkImageViewType vkImageType;
        switch (type)
        {
        case Texture::Texture2D:
            if (layerCount > 1)
                vkImageType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
            else
                vkImageType = VK_IMAGE_VIEW_TYPE_2D;
            break;
        case Texture::CubeMap:
            vkImageType = VK_IMAGE_VIEW_TYPE_CUBE;
            break;
        default:
            assert(false);
        }

		m_imageView.Init(gVulkan.GetVkDevice(), m_image.vkImage, vkImageType, image.m_format, VK_IMAGE_ASPECT_COLOR_BIT, layerCount);
	}
	~VulkanTexture()
	{
		// TODO: consistency fail
		m_imageView.Done(gVulkan.GetVkDevice());
		m_image.Done(&gVulkan.m_logicalDevice);
	}

	Image m_image;
	ImageView m_imageView;
};

class VulkanTextureSampler : public TextureSampler
{
public:
	VulkanTextureSampler(const TextureSamplerSetup& samplerSetup)
	{
		// TODO: use the samplerSetup!
		m_imageSampler.Init(gVulkan.GetVkDevice());
	}
	~VulkanTextureSampler()
	{
		m_imageSampler.Done(gVulkan.GetVkDevice());
	}

	ImageSampler m_imageSampler;
};
