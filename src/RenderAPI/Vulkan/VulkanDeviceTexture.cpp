#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Derived/VulkanTexture.h"
#include "RenderAPI/Vulkan/Derived/VulkanTextureSampler.h"

Texture* Device::CreateTexture(const TextureSetup& setup)
{
    return VulkanTexture::CreateFromFile(setup);
}

// TODO: move more of this code into VulkanTexture::CreateStagingTexture() and reduce publics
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
    VulkanTexture* deviceTexture = VulkanTexture::CreateStagingTexture(
        dstName, deviceOtherTexture->GetWidth(), deviceOtherTexture->GetHeight(), deviceOtherTexture->GetDepth(), 1, layerCount, textureType,
        deviceOtherTexture->GetDeviceRenderTargetFormat(), deviceOtherTexture->GetVkFormat());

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
    return VulkanTexture::CreateBackBufferRenderTarget(debugName.NameOrEmpty(), gVulkan.m_swapChain);
}

Texture* Device::CreateRenderTarget(const ResourceName& debugName, const unsigned int width, const unsigned int height, const unsigned int depth, DeviceRenderTargetFormat format, const unsigned int numMips, const unsigned int numLayers)
{
    return VulkanTexture::CreateRenderTarget(
        debugName.NameOrEmpty(), width, height, depth, numMips, numLayers, format);
}

Texture* Device::CreateDepthBuffer(const ResourceName& debugName, const unsigned int width, const unsigned int height)
{
    return VulkanTexture::CreateDepthBuffer(debugName.NameOrEmpty(), width, height);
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

TextureSampler* Device::CreateTextureSampler(const TextureSamplerSetup& samplerSetup)
{
    return new VulkanTextureSampler(samplerSetup);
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

void Device::SetLastUseOfRenderTargetInFrame(Texture* texture)
{
#ifdef VK_ALL_TEXTURES_START_UNDEFINED
    VulkanTexture* deviceTexture = (VulkanTexture*)texture;
    Image& image = const_cast<Image&>(deviceTexture->GetCurrentSwapImage());

    image.SetImageLayout(0, image.m_mipLevels, 0, image.m_numLayers, VK_IMAGE_LAYOUT_UNDEFINED);
#endif
}
