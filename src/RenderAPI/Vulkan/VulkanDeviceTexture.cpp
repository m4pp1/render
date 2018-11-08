#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/VulkanDeviceTexture.h"

Texture* Device::CreateTexture(const TextureSetup& setup, int* loadResult)
{
	// tbh, it feels a bit like there should be some platform neutral code helping us

	// most samples i have seem to try to load from full paths, generally the textures are in the same dir
    std::vector<std::string> unpathedFilenames;

    //if (stripPath) // TODO: surely we need to catch this platform neutral? in dx11 i have the same hack in Device::LoadTexture()
    for(std::vector<std::string>::const_iterator iter = setup.m_filenames.begin(); iter != setup.m_filenames.end(); ++iter)
	{
        std::string filename = *iter; // nb. *copy*

		const char* lastSlash = strchr(filename.c_str(), L'/');
		if (lastSlash)
			filename = lastSlash + 1;

        unpathedFilenames.push_back(filename);
	}

    VkImageCreateFlagBits flags;
    if (setup.m_isCubeMap)
        flags = VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;
    else
        flags = (VkImageCreateFlagBits)0;

	Image image;
	image.InitFromFile(&gVulkan.m_logicalDevice, gVulkan.m_tempCommandBuffer, unpathedFilenames, flags);

	return new VulkanTexture(image, setup.m_name, image.m_width, image.m_height, setup.m_isCubeMap ? Texture::CubeMap : Texture::Texture2D, (int)setup.m_filenames.size());
}

TextureSampler* Device::CreateTextureSampler(const TextureSamplerSetup& samplerSetup)
{
	return new VulkanTextureSampler(samplerSetup);
}
