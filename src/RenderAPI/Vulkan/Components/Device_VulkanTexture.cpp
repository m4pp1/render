#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Device_Vulkan.h"
#include "RenderAPI/Vulkan/Components/Types/VulkanTexture.h"

Texture* Device::CreateTexture(const TextureSetup& setup, int* loadResult)
{
	// TODO: support anything other than Texture::Texture2D
	// tbh, it feels a bit like there should be some platform neutral code helping us
	const char* filename = setup.m_filenames[0].c_str();

	// most samples i have seem to try to load from full paths, generally the textures are in the same dir
	//if (stripPath) // TODO: surely we need to catch this platform neutral? in dx11 i have the same hack in Device::LoadTexture()
	{
		const char* lastSlash = strchr(filename, L'/');
		if (lastSlash)
			filename = lastSlash + 1;
	}

	Image image;
	image.InitFromFile(&gVulkan.m_logicalDevice, gVulkan.m_tempCommandBuffer, filename);

	return new VulkanTexture(image, setup.m_name, image.m_width, image.m_height, Texture::Texture2D);
}

TextureSampler* Device::CreateTextureSampler(const TextureSamplerSetup& samplerSetup)
{
	return new VulkanTextureSampler(samplerSetup);
}
