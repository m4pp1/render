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
	image.InitFromFile(&gVulkan.m_logicalDevice, gVulkan.m_tempCommandBuffer, unpathedFilenames, flags, setup.m_allowMapRead);

	return new VulkanTexture(image, setup.m_name, image.m_width, image.m_height, setup.m_isCubeMap ? Texture::CubeMap : Texture::Texture2D, (int)setup.m_filenames.size(), false);
}

Texture* Device::CreateStagingTextureToRead(Texture* srcTexture)
{
    VulkanTexture* deviceSrcTexture = (VulkanTexture*)srcTexture;
    const Image& srcImage = deviceSrcTexture->m_image;
    const VkImageUsageFlagBits usage = VkImageUsageFlagBits(
        VK_IMAGE_USAGE_TRANSFER_DST_BIT | // needs to be a dst, so we can copy from the srcTexture to us
        VK_IMAGE_USAGE_TRANSFER_SRC_BIT); // but must also be a src, so we can copy from this texture, to a staging buffer

    Image dstImage;
    dstImage.Init(
        &gVulkan.m_logicalDevice, 
        srcImage.m_width, srcImage.m_height, srcImage.m_layers,
        srcImage.m_format, 
        VK_IMAGE_TILING_LINEAR,
        0, 
        usage); 

    std::string dstName = srcTexture->GetName();
    dstName.append("staging");

    return new VulkanTexture(dstImage, dstName, srcImage.m_width, srcImage.m_height, Texture::Texture2D, srcImage.m_layers, true);
}

void Device::CopyTexture(Texture* srcTexture, Texture* dstTexture)
{
    VulkanTexture* deviceSrcTexture = (VulkanTexture*)srcTexture;
    VulkanTexture* deviceDstTexture = (VulkanTexture*)dstTexture;

    VulkanTexture::Copy(deviceSrcTexture, deviceDstTexture);
}

TextureSampler* Device::CreateTextureSampler(const TextureSamplerSetup& samplerSetup)
{
	return new VulkanTextureSampler(samplerSetup);
}

void* Device::Map(Texture* texture, UINT lod, bool read, bool write, UINT* rowPitch, UINT* depthPitch)
{
    VulkanTexture* deviceTexture = (VulkanTexture*)texture;
    assert(read && !write);
    return deviceTexture->MapRead(&gVulkan.m_logicalDevice, gVulkan.m_tempCommandBuffer, gVulkan.GetQueue(), rowPitch, depthPitch);
}

void Device::Unmap(Texture* texture, UINT lod)
{
    VulkanTexture* deviceTexture = (VulkanTexture*)texture;

    return deviceTexture->Unmap(&gVulkan.m_logicalDevice);
}
