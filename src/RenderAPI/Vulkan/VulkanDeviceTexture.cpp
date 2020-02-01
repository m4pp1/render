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
    image.InitFromFile(&gVulkan.m_logicalDevice, gVulkan.m_tempCommandBuffer, setup.m_name.c_str(), unpathedFilenames, flags, setup.m_allowMapRead, setup.m_forceLinear, true);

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

    VulkanTexture* deviceTexture = new VulkanTexture(setup.m_name, image.m_width, image.m_height, 1, image.m_mipLevels, image.m_numLayers, setup.m_isCubeMap ? Texture::CubeMap : Texture::Texture2D, textureFlags);
    deviceTexture->AddImage(image);
    deviceTexture->Create((int)setup.m_filenames.size(), VK_IMAGE_ASPECT_COLOR_BIT, false, false);
    return deviceTexture;
}

static Texture* CreateStagingTexture(Texture* otherTexture, const Texture::Type textureType)
{
    VulkanTexture* deviceOtherTexture = (VulkanTexture*)otherTexture;

    VkImageUsageFlagBits usage;
    switch (textureType)
    {
    case Texture::Type::StagingRead:
        usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT; // we'll copy *to* a StagingRead
        break;
    case Texture::Type::StagingWrite:
        usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT; // we'll copy *from* a StagingWrite
        break;
    default:
        assert(false);
    }

    std::string dstName = otherTexture->GetName();
    dstName.append("staging");

    const int layerCount = deviceOtherTexture->GetImage(0).m_numLayers;
    VulkanTexture* deviceTexture = new VulkanTexture(dstName, deviceOtherTexture->GetWidth(), deviceOtherTexture->GetHeight(), deviceOtherTexture->GetDepth(), 1, layerCount, textureType, Texture::Flag_None);
    deviceTexture->SetStagingFormat(deviceOtherTexture->GetVkFormat());

    for (size_t swapIndex = 0; swapIndex < deviceOtherTexture->GetNumImages(); ++swapIndex)
    {
        const Image& srcImage = deviceOtherTexture->GetImage(swapIndex);
        char bufferName[256];
        sprintf_s(bufferName, "%s-%d", dstName.c_str(), (int)swapIndex);

        // note: we don't add *any* Images only Buffers
        Buffer dstBuffer;
        dstBuffer.InitBase(
            &gVulkan.m_logicalDevice,
            bufferName,
            srcImage.m_size,
            usage,
            HeapType_Staging);

        //char bufferName[256];
        //sprintf_s(bufferName, "%s-%d", dstName.c_str(), (int)swapIndex);
        dstBuffer.SetDebugName(&gVulkan.m_logicalDevice, bufferName); // TODO: rework-debug-name

        deviceTexture->AddStagingBuffer(dstBuffer);
    }

#if 0 // causes more problems than it solves
    deviceTexture->Create(layerCount, VK_IMAGE_ASPECT_COLOR_BIT, /*TODO:unhack*/false, true);
#endif

    return deviceTexture;
}

Texture* Device::CreateStagingTextureToWrite(Texture* dstTexture)
{
    return CreateStagingTexture(dstTexture, Texture::StagingWrite);
}

Texture* Device::CreateStagingTextureToRead(Texture* srcTexture)
{
    return CreateStagingTexture(srcTexture, Texture::StagingRead);
}

Texture* Device::CreateBackBufferRenderTarget(const ResourceName& debugName, const unsigned int width, const unsigned int height)
{
    VulkanTexture* deviceTexture = new VulkanTexture(debugName.NameOrEmpty(), width, height, 1, 1, 1, Texture::RenderTarget, Texture::Flag_Present);
    deviceTexture->CreateBackBufferRenderTarget(gVulkan.m_swapChain);
    return deviceTexture;
}

Texture* Device::CreateRenderTarget(const ResourceName& debugName, const unsigned int width, const unsigned int height, const unsigned int depth, DeviceRenderTargetFormat format, const unsigned int numMips, const unsigned int numLayers)
{
    UINT textureFlags = 0;
    if (VulkanTexture::NeedsSwizzle(format))
        textureFlags |= Texture::Flag_HasSwizzle;
    VulkanTexture* deviceTexture = new VulkanTexture(debugName.NameOrEmpty(), width, height, depth, numMips, numLayers, Texture::RenderTarget, textureFlags);
    deviceTexture->CreateRenderTarget(width, height, depth, numMips, numLayers, format); // TBH it's pretty weird to pass all these in when we've just passed them to the ctor
    return deviceTexture;
}

Texture* Device::CreateDepthBuffer(const ResourceName& debugName, const unsigned int width, const unsigned int height)
{
    VulkanTexture* deviceTexture = new VulkanTexture(debugName.NameOrEmpty(), width, height, 1, 1, 1, Texture::DepthBuffer, Texture::Flag_None);
    deviceTexture->CreateDepthBuffer(width, height);
    return deviceTexture;
}

#if 0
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
#else
void Device::CopyTexture(Texture* srcTexture, Texture* dstTexture, const bool immediate)
{
    VulkanTexture* deviceSrcTexture = (VulkanTexture*)srcTexture;
    VulkanTexture* deviceDstTexture = (VulkanTexture*)dstTexture;

    VulkanTexture::Copy(deviceSrcTexture, deviceDstTexture, immediate);
}
#endif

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

#if 0
    // note: writes will happen to the copy command buffer
    assert(gVulkan.m_copyCommandBuffer);
    return deviceTexture->Unmap(&gVulkan.m_logicalDevice, /*gVulkan.m_tempCommandBuffer*/gVulkan.m_copyCommandBuffer, gVulkan.GetQueue());
#else
    // above remark doesn't seem to make sense, plus we explicitly passed the tempCommandBuffer in Map()
    return deviceTexture->Unmap(&gVulkan.m_logicalDevice, gVulkan.m_tempCommandBuffer, gVulkan.GetQueue());
#endif
}

void Device::TransitionTextureLayout(Texture* texture, TextureLayout oldLayout, TextureLayout newLayout)
{
#if 0
    VulkanTexture* deviceTexture = (VulkanTexture*)texture;
    const Image& image = deviceTexture->GetCurrentSwapImage();

    const bool isDepthStencil = (texture->GetType() == Texture::DepthBuffer);
    VkImageLayout vkOldLayout = VulkanTexture::StaticTextureLayoutToVkLayout(oldLayout, isDepthStencil);
    VkImageLayout vkNewLayout = VulkanTexture::StaticTextureLayoutToVkLayout(newLayout, isDepthStencil);
    VkImageAspectFlagBits vkAspect = isDepthStencil ? VkImageAspectFlagBits(VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT) : VK_IMAGE_ASPECT_COLOR_BIT;

    image.TransitionImageLayout(
        gVulkan.m_currCommandBuffer->Get(),
        image.m_numLayers, image.m_mipLevels,
        image.m_format,
        vkOldLayout,
        vkNewLayout,
        vkAspect);
#else
    assert(false);
#endif
}

void Device::SetLastUseOfRenderTargetInFrame(Texture* texture)
{
#ifdef VK_ALL_TEXTURES_START_UNDEFINED
    VulkanTexture* deviceTexture = (VulkanTexture*)texture;
    Image& image = const_cast<Image&>(deviceTexture->GetCurrentSwapImage());

    image.SetImageLayout(0, image.m_mipLevels, 0, image.m_numLayers, VK_IMAGE_LAYOUT_UNDEFINED);
#endif
}
