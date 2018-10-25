#include "stdafx.h"
#include "Device.h"
#include "Texture/Texture.h"
#include "Texture/TextureSetup.h"
#include "Texture/TextureSampler.h"
#include "SDK/Vulkan/Abstractions/LogicalDevice.h"
#include "SDK/Vulkan/Abstractions/Image.h"
#include "SDK/Vulkan/Abstractions/ImageSampler.h"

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

Texture* Device::CreateTexture(const TextureSetup& setup, int* loadResult)
{
	// TODO: support anything other than Texture::Texture2D
	// tbh, it feels a bit like there should be some platform neutral code helping us
	const char* filename = setup.m_filenames[0].c_str();

	Image image;
	image.InitFromFile(m_logicalDevice, m_tempCommandBuffer, filename);

	return new VulkanTexture(image, setup.m_name, image.m_width, image.m_height, Texture::Texture2D);
}

TextureSampler* Device::CreateTextureSampler(const TextureSamplerSetup& samplerSetup)
{
	return new VulkanTextureSampler(samplerSetup);
}
