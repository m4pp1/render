#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Derived/VulkanTexture.h"
#include "RenderAPI/Vulkan/Derived/VulkanTextureSampler.h"

Texture* Device::CreateTexture(const TextureSetup& setup)
{
    // tbh, it feels a bit like there should be some platform neutral code helping us

    // most samples i have seem to try to load from full paths, generally the textures are in the same dir
    std::vector<std::string> unpathedFilenames;

    //if (stripPath) // TODO: surely we need to catch this platform neutral? in dx11 i have the same hack in Device::LoadTexture()
    for(std::vector<std::string>::const_iterator iter = setup.m_filenames.begin(); iter != setup.m_filenames.end(); ++iter)
    {
        std::string filename = *iter; // nb. *copy*

        if (setup.m_stripPath)
        {
            const char* lastSlash = strchr(filename.c_str(), L'/');
            if (lastSlash)
                filename = lastSlash + 1;
        }

        unpathedFilenames.push_back(filename);
    }

    VkImageCreateFlagBits flags;
    if (setup.m_isCubeMap)
        flags = VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;
    else
        flags = (VkImageCreateFlagBits)0;

    Image image;
    image.InitFromFile(&gVulkan.m_logicalDevice, gVulkan.m_tempCommandBuffer, unpathedFilenames, flags, setup.m_allowMapRead, setup.m_forceLinear, true);

    UINT textureFlags = 0;
    switch (image.m_format)
    {
    case VK_FORMAT_R8_SNORM:
    case VK_FORMAT_R8G8_SNORM:
    case VK_FORMAT_R8G8B8_SNORM:
    case VK_FORMAT_B8G8R8_SNORM:
    case VK_FORMAT_R8G8B8A8_SNORM:
    case VK_FORMAT_B8G8R8A8_SNORM:
    case VK_FORMAT_A8B8G8R8_SNORM_PACK32:
    case VK_FORMAT_A2R10G10B10_SNORM_PACK32:
    case VK_FORMAT_A2B10G10R10_SNORM_PACK32:
    case VK_FORMAT_R16_SNORM:
    case VK_FORMAT_R16G16_SNORM:
    case VK_FORMAT_R16G16B16_SNORM:
    case VK_FORMAT_R16G16B16A16_SNORM:
    case VK_FORMAT_BC4_SNORM_BLOCK:
    case VK_FORMAT_BC5_SNORM_BLOCK:
    case VK_FORMAT_EAC_R11_SNORM_BLOCK:
    case VK_FORMAT_EAC_R11G11_SNORM_BLOCK:
        textureFlags |= Texture::Flag_SNORM;
        break;
    }

    VulkanTexture* deviceTexture = new VulkanTexture(setup.m_name, image.m_width, image.m_height, image.m_mipLevels, setup.m_isCubeMap ? Texture::CubeMap : Texture::Texture2D, textureFlags);
    deviceTexture->AddImage(image);
    deviceTexture->Create((int)setup.m_filenames.size(), VK_IMAGE_ASPECT_COLOR_BIT, false, false);
    return deviceTexture;
}

Texture* Device::CreateStagingTextureToRead(Texture* srcTexture)
{
    VulkanTexture* deviceSrcTexture = (VulkanTexture*)srcTexture;
    //assert(deviceSrcTexture->m_images.size() == 1); << removing for now, we only need srcImage for dimensions, nothing more

    const Image& srcImage = deviceSrcTexture->GetImage(0);
    const VkImageUsageFlagBits usage = VkImageUsageFlagBits(
        VK_IMAGE_USAGE_TRANSFER_DST_BIT | // needs to be a dst, so we can copy from the srcTexture to us
        VK_IMAGE_USAGE_TRANSFER_SRC_BIT); // but must also be a src, so we can copy from this texture, to a staging buffer

    Image dstImage;
    dstImage.Init(
        &gVulkan.m_logicalDevice, 
        srcImage.m_width, srcImage.m_height, srcImage.m_layers,
        /*srcImage.m_mipLevels*/1, // we can only create VK_IMAGE_TILING_LINEAR with 1 mip level, so force 1 mip level
        srcImage.m_format, 
        VK_IMAGE_TILING_LINEAR,
        0, 
        usage); 

    std::string dstName = srcTexture->GetName();
    dstName.append("staging");

    VulkanTexture* deviceTexture = new VulkanTexture(dstName, srcImage.m_width, srcImage.m_height, 1, Texture::Texture2D, Texture::Flag_None);
    deviceTexture->AddImage(dstImage);
    deviceTexture->Create(srcImage.m_layers, VK_IMAGE_ASPECT_COLOR_BIT, /*TODO:unhack*/false, true);
    return deviceTexture;
}

Texture* Device::CreateBackBufferRenderTarget(const ResourceName& debugName, const unsigned int width, const unsigned int height)
{
    VulkanTexture* deviceTexture = new VulkanTexture(debugName.m_text, width, height, 1, Texture::RenderTarget, Texture::Flag_None);
    deviceTexture->CreateBackBufferRenderTarget(gVulkan.m_swapChain);
    return deviceTexture;
}

Texture* Device::CreateRenderTarget(const ResourceName& debugName, const unsigned int width, const unsigned int height, DeviceRenderTargetFormat format)
{
    UINT textureFlags = 0;
    if (VulkanTexture::NeedsSwizzle(format))
        textureFlags |= Texture::Flag_HasSwizzle;
    VulkanTexture* deviceTexture = new VulkanTexture(debugName.m_text, width, height, 1, Texture::RenderTarget, textureFlags);
    deviceTexture->CreateRenderTarget(width, height, format);
    return deviceTexture;
}

Texture* Device::CreateDepthBuffer(const ResourceName& debugName, const unsigned int width, const unsigned int height)
{
    VulkanTexture* deviceTexture = new VulkanTexture(debugName.m_text, width, height, 1, Texture::DepthBuffer, Texture::Flag_None);
    deviceTexture->CreateDepthBuffer(width, height);
    return deviceTexture;
}

void Device::CopyTexture(Texture* srcTexture, Texture* dstTexture)
{
    VulkanTexture* deviceSrcTexture = (VulkanTexture*)srcTexture;
    VulkanTexture* deviceDstTexture = (VulkanTexture*)dstTexture;

    VulkanTexture::Copy(deviceSrcTexture, deviceDstTexture);
}

void Device::CopyCurrentSwapIndexToStaging(Texture* srcTexture, Texture* dstTexture, bool immediate)
{
    VulkanTexture* deviceSrcTexture = (VulkanTexture*)srcTexture;
    VulkanTexture* deviceDstTexture = (VulkanTexture*)dstTexture;

    VulkanTexture::CopyCurrentSwapIndexToStaging(deviceSrcTexture, deviceDstTexture, immediate);
}

TextureSampler* Device::CreateTextureSampler(const TextureSamplerSetup& samplerSetup, const size_t mipLevels)
{
    return new VulkanTextureSampler(samplerSetup, mipLevels);
}

void* Device::Map(Texture* texture, UINT lod, bool read, bool write, UINT* rowPitch, UINT* depthPitch)
{
    VulkanTexture* deviceTexture = (VulkanTexture*)texture;

    VulkanTexture::MapType mapType = (read) ? VulkanTexture::MapType_Read : VulkanTexture::MapType_Write;
    assert(read || write);

    return deviceTexture->Map(&gVulkan.m_logicalDevice, gVulkan.m_tempCommandBuffer, gVulkan.GetQueue(), mapType, rowPitch, depthPitch);
}

void Device::Unmap(Texture* texture, UINT lod)
{
    VulkanTexture* deviceTexture = (VulkanTexture*)texture;

    // note: writes will happen to the copy command buffer
    assert(gVulkan.m_copyCommandBuffer);
    return deviceTexture->Unmap(&gVulkan.m_logicalDevice, /*gVulkan.m_tempCommandBuffer*/gVulkan.m_copyCommandBuffer, gVulkan.GetQueue());
}

void Device::TransitionTextureLayout(Texture* texture, TextureLayout oldLayout, TextureLayout newLayout)
{
    VulkanTexture* deviceTexture = (VulkanTexture*)texture;
    const Image& image = deviceTexture->GetCurrentSwapImage();

    const bool isDepthStencil = (texture->GetType() == Texture::DepthBuffer);
    VkImageLayout vkOldLayout = VulkanTexture::StaticTextureLayoutToVkLayout(oldLayout, isDepthStencil);
    VkImageLayout vkNewLayout = VulkanTexture::StaticTextureLayoutToVkLayout(newLayout, isDepthStencil);
    VkImageAspectFlagBits vkAspect = isDepthStencil ? VkImageAspectFlagBits(VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT) : VK_IMAGE_ASPECT_COLOR_BIT;

    image.TransitionImageLayout(
        gVulkan.m_currCommandBuffer->Get(),
        image.m_layers, image.m_mipLevels,
        image.m_format,
        vkOldLayout,
        vkNewLayout,
        vkAspect);
}
