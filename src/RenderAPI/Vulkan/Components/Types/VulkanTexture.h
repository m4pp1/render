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
	VulkanTexture(const Image& image, const std::string& name, UINT width, UINT height, Type type)
		: Texture(name, width, height, type)
		, m_image(image)
	{
		m_imageView.Init(Device::sm_device->m_logicalDevice->GetDevice(), m_image.vkImage, VK_IMAGE_VIEW_TYPE_2D, image.m_format, VK_IMAGE_ASPECT_COLOR_BIT);
	}
	~VulkanTexture()
	{
		// TODO: consistency fail
		m_imageView.Done(Device::sm_device->m_logicalDevice->GetDevice());
		m_image.Done(Device::sm_device->m_logicalDevice);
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
		m_imageSampler.Init(Device::sm_device->m_logicalDevice->GetDevice());
	}
	~VulkanTextureSampler()
	{
		m_imageSampler.Done(Device::sm_device->m_logicalDevice->GetDevice());
	}

	ImageSampler m_imageSampler;
};
