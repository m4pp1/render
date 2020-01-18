#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanTexture.h"
#include "RenderAPI/Vulkan/Derived/VulkanRenderPass.h" // for VK_STRICT_INITIAL_LAYOUT
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/DeviceOptions.h"

//#define FORCE_FLOAT_TEXTURES

bool VulkanTexture::IsMono(DeviceRenderTargetFormat format)
{
    switch (format)
    {
    case DeviceRenderTargetFormat_R_Float:
    case DeviceRenderTargetFormat_R_U8_Linear:
        return true;
    }

    return false;
}

VulkanTexture::VulkanTexture(const std::string& name, UINT width, UINT height, UINT depth, UINT mipLevels, Type type, UINT flags)
    : Texture(name, width, height, depth, mipLevels, type, flags)
    , m_renderTargetFormat(num_DeviceRenderTargetFormat)
    , m_targetsSwapChain(false)
    , m_mapType(MapType_None)
{
    m_images.reserve(MaxImages);
    m_rImageViews.reserve(MaxImages);
    m_wImageViews.reserve(MaxImages);

    InternalClear(&gVulkan.m_logicalDevice, false);

    TextureManager::Register(this);
}

void VulkanTexture::Create(int layerCount, VkImageAspectFlags aspectMask, bool isMono, bool isExclusivelyStagingTexture)
{
    assert(!m_rImageViews.size());
    assert(!m_wImageViews.size());

    for (Image& image : m_images)
    {
        m_isExclusivelyStagingTexture = isExclusivelyStagingTexture;

        VkImageViewType vkImageViewType;
        switch (GetType())
        {
        case Texture::Texture2D:
        case Texture::DepthBuffer:
        case Texture::RenderTarget:
            if (GetDepth() > 1)
            {
                assert(layerCount == 1);
                vkImageViewType = VK_IMAGE_VIEW_TYPE_3D;
            }
            else
            {
                if (layerCount > 1)
                    vkImageViewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
                else
                    vkImageViewType = VK_IMAGE_VIEW_TYPE_2D;
            }
            break;
        case Texture::CubeMap:
            vkImageViewType = VK_IMAGE_VIEW_TYPE_CUBE;
            break;
        default:
            assert(false);
        }

        VkComponentMapping vkWComponentMapping;
        vkWComponentMapping.r = VK_COMPONENT_SWIZZLE_IDENTITY;
        vkWComponentMapping.g = VK_COMPONENT_SWIZZLE_IDENTITY;
        vkWComponentMapping.b = VK_COMPONENT_SWIZZLE_IDENTITY;
        vkWComponentMapping.a = VK_COMPONENT_SWIZZLE_IDENTITY;

        VkComponentMapping vkRComponentMapping;
        if (isMono)
        {
            // this seems to be how dx11 works
            vkRComponentMapping.r = VK_COMPONENT_SWIZZLE_IDENTITY;
            vkRComponentMapping.g = VK_COMPONENT_SWIZZLE_ZERO;
            vkRComponentMapping.b = VK_COMPONENT_SWIZZLE_ZERO;
            vkRComponentMapping.a = VK_COMPONENT_SWIZZLE_ZERO;
        }
        else
        {
            vkRComponentMapping = vkWComponentMapping;
        }

        if (isExclusivelyStagingTexture)
            ;
        else
        {
            {
                // nb. strip out stencil aspect, if we specify a combined aspect it fails when we try to create a material to read from it (assumption: for depthstencil, we're reading depth)
                ImageView rImageView;
                rImageView.Init(gVulkan.GetVkDevice(), image.m_vkImage, vkImageViewType, image.m_format, vkRComponentMapping, aspectMask & ~VK_IMAGE_ASPECT_STENCIL_BIT, layerCount, image.m_mipLevels);
                m_rImageViews.push_back(rImageView);
            }

            {
                ImageView wImageView;
                wImageView.Init(gVulkan.GetVkDevice(), image.m_vkImage, vkImageViewType, image.m_format, vkWComponentMapping, aspectMask, layerCount, image.m_mipLevels);
                m_wImageViews.push_back(wImageView);
            }
        }
    }

    UpdateName();
}

void VulkanTexture::CreateRenderTarget(const unsigned int width, const unsigned int height, const unsigned int depth, DeviceRenderTargetFormat format)
{
    assert(GetType() == Texture::RenderTarget);
    assert(!m_images.size());

    VkFormat vkFormat;
    bool isMono = IsMono(format);

    // TODO: probably this should move to Vulkan class
    switch (format)
    {
    case DeviceRenderTargetFormat_BackBufferCompatible:
    case DeviceRenderTargetFormat_ARGB_U8:
        #ifdef FORCE_FLOAT_TEXTURES
        vkFormat = VK_FORMAT_R32G32B32A32_SFLOAT;
        #elif defined(USE_SRGB)
        vkFormat = VK_FORMAT_B8G8R8A8_SRGB; // TODO: remove hardcode (hacked to what my current format is)
        #else
        vkFormat = VK_FORMAT_B8G8R8A8_UNORM; // TODO: remove hardcode (hacked to what my current format is)
        #endif
        break;
    case DeviceRenderTargetFormat_ARGB_U8_Linear:
        vkFormat = VK_FORMAT_B8G8R8A8_UNORM;
        break;
    case DeviceRenderTargetFormat_ARGB_Float:
        vkFormat = VK_FORMAT_R32G32B32A32_SFLOAT;
        break;
    case DeviceRenderTargetFormat_R_Float:
        vkFormat = VK_FORMAT_R32_SFLOAT;
        break;
    case DeviceRenderTargetFormat_R_U8_Linear:
        // vulkan won't create VK_FORMAT_R8_SRGB, plus i used a unorm format on dx11 anyway
        // so i think below code is a mixup
        //#if defined(USE_SRGB)
        //vkFormat = VK_FORMAT_R8_SRGB;
        //#else
        vkFormat = VK_FORMAT_R8_UNORM;
        //#endif
        break;
    case DeviceRenderTargetFormat_RG_U16_Linear:
        vkFormat = VK_FORMAT_R16G16_UINT;
        break;
    case DeviceRenderTargetFormat_RG_U16_Float:
        vkFormat = VK_FORMAT_R16G16_SFLOAT;
        break;
    default:
        assert(false);
        break;
    }

    {
        #ifdef VK_STRICT_INITIAL_LAYOUT
        CommandBufferBlock cmdBlock(gVulkan.m_tempCommandBuffer, gVulkan.GetQueue());
        #endif

        #ifdef USE_BUFFER_PER_SWAP_INDEX
        for (size_t swapIndex = 0; swapIndex < gVulkan.m_swapChain.GetNum(); ++swapIndex)
        #else
        #endif
        {
            Image image;
            image.Init(
                &gVulkan.m_logicalDevice,
                GetName().c_str(),
                width, height, depth,
                1,
                1,
                vkFormat,
                VK_IMAGE_TILING_OPTIMAL,
                0,
                VkImageUsageFlagBits(VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT /*RenderPass needs:*/ | VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT /*TODO:only AdaptLum needs*/ | VK_IMAGE_USAGE_TRANSFER_SRC_BIT /*TODO:only mapWrite textures need*/ | VK_IMAGE_USAGE_TRANSFER_DST_BIT));

            #ifdef VK_STRICT_INITIAL_LAYOUT
            image.TransitionImageLayout(
                cmdBlock.Get(),
                1, 1,
                vkFormat,
                VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                VK_IMAGE_ASPECT_COLOR_BIT);
            #endif

            m_images.push_back(image);
        }
    }

    Create(1, VK_IMAGE_ASPECT_COLOR_BIT, isMono, false);
    m_renderTargetFormat = format;
}

void VulkanTexture::CreateDepthBuffer(const unsigned int width, const unsigned int height)
{
    assert(GetType() == Texture::DepthBuffer);
    assert(!m_images.size());

    VkImageAspectFlagBits aspectFlags = (VkImageAspectFlagBits)(VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT);
    VkExtent2D vkExtent = gVulkan.m_swapChain.GetExtent();

    Image image;
    image.InitDepthBuffer(
        &gVulkan.m_logicalDevice,
        GetName().c_str(),
        vkExtent.width,
        vkExtent.height,
        VkImageUsageFlagBits(VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | /*if reading*/ VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT));

    #ifdef VK_STRICT_INITIAL_LAYOUT
    {
        CommandBufferBlock cmdBlock(gVulkan.m_tempCommandBuffer, gVulkan.GetQueue());

        image.TransitionImageLayout(
            cmdBlock.Get(),
            1, 1,
            Image::sDepthFormat,
            VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
            aspectFlags);
    }
    #endif

    m_images.push_back(image);
    Create(1, aspectFlags, false, false);
}

// note: since this is for the back buffer (not any other render target), we must create an image per swapChain.GetNum()
void VulkanTexture::CreateBackBufferRenderTarget(const SwapChain& swapChain)
{
    m_renderTargetFormat = DeviceRenderTargetFormat::DeviceRenderTargetFormat_BackBufferCompatible;
    m_targetsSwapChain = true;

    const std::vector<SwapChain::SwapIndexData> swapIndexData = swapChain.GetSwapIndexData();
    VkDevice logicalDevice = gVulkan.GetVkDevice();

    assert(!m_images.size() && !m_rImageViews.size() && !m_wImageViews.size());

    m_images.resize(swapChain.GetNum());
    m_rImageViews.resize(swapChain.GetNum());
    m_wImageViews.resize(swapChain.GetNum());

    #ifdef VK_STRICT_INITIAL_LAYOUT
    CommandBufferBlock cmdBlock(gVulkan.m_tempCommandBuffer, gVulkan.GetQueue());
    #endif
    {
        VkComponentMapping vkComponentMapping;
        vkComponentMapping.r = VK_COMPONENT_SWIZZLE_IDENTITY;
        vkComponentMapping.g = VK_COMPONENT_SWIZZLE_IDENTITY;
        vkComponentMapping.b = VK_COMPONENT_SWIZZLE_IDENTITY;
        vkComponentMapping.a = VK_COMPONENT_SWIZZLE_IDENTITY;

        for (size_t swapIndex = 0; swapIndex < swapChain.GetNum(); ++swapIndex)
        {
            m_images[swapIndex].m_vkImage = swapIndexData[swapIndex].m_vkSwapChainImage;
            m_images[swapIndex].m_width = swapChain.GetExtent().width;
            m_images[swapIndex].m_height = swapChain.GetExtent().height;
            m_images[swapIndex].m_depth = 1;
            m_images[swapIndex].m_layers = 1;
            m_images[swapIndex].m_mipLevels = 1;
            m_images[swapIndex].m_format = swapChain.GetFormat();
            m_rImageViews[swapIndex].Init(logicalDevice, m_images[swapIndex].m_vkImage, VK_IMAGE_VIEW_TYPE_2D, swapChain.GetFormat(), vkComponentMapping, VK_IMAGE_ASPECT_COLOR_BIT, 1, 1);
            m_wImageViews[swapIndex].Init(logicalDevice, m_images[swapIndex].m_vkImage, VK_IMAGE_VIEW_TYPE_2D, swapChain.GetFormat(), vkComponentMapping, VK_IMAGE_ASPECT_COLOR_BIT, 1, 1);

            #ifdef VK_STRICT_INITIAL_LAYOUT
            m_images[swapIndex].TransitionImageLayout(
                cmdBlock.Get(),
                1, 1,
                swapChain.GetFormat(),
                VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                VK_IMAGE_ASPECT_COLOR_BIT);
            #endif
        }
    }
}

VulkanTexture::~VulkanTexture()
{
    // TODO: consistency fail LogicalDevice vs vkLogicalDevice
    for(ImageView& imageView : m_rImageViews)
        imageView.Done(gVulkan.GetVkDevice());
    m_rImageViews.clear();

    for (ImageView& imageView : m_wImageViews)
        imageView.Done(gVulkan.GetVkDevice());
    m_wImageViews.clear();

    if (m_targetsSwapChain)
    {
        // SwapChain will delete images
    }
    else
    {
        for (Image& image : m_images)
            image.Done(&gVulkan.m_logicalDevice);
    }
    m_images.clear();

    for (Buffer& buffer : m_stagingBuffers)
        buffer.Done(&gVulkan.m_logicalDevice);
    m_stagingBuffers.clear();
}

void VulkanTexture::UpdateName()
{
    const char* texName = GetName().c_str();

    for (Image& image : m_images)
    {
        char objName[256];
        sprintf_s(objName, "%s-image", texName);

        gVulkan.SetObjectName(VK_OBJECT_TYPE_IMAGE, (uint64_t)image.m_vkImage, objName);

        sprintf_s(objName, "%s-buffer", texName);
        gVulkan.SetObjectName(VK_OBJECT_TYPE_DEVICE_MEMORY, (uint64_t)image.m_vkMemory, objName);
    }

    for (ImageView& imageView : m_rImageViews)
    {
        char objName[256];
        sprintf_s(objName, "%s-imageViewR", texName);

        gVulkan.SetObjectName(VK_OBJECT_TYPE_IMAGE_VIEW, (uint64_t)imageView.m_vkImageView, objName);
    }

    for (ImageView& imageView : m_wImageViews)
    {
        char objName[256];
        sprintf_s(objName, "%s-imageViewW", texName);

        gVulkan.SetObjectName(VK_OBJECT_TYPE_IMAGE_VIEW, (uint64_t)imageView.m_vkImageView, objName);
    }
}

// - if this is being done frequently, you may want to cache the staging buffer
// - slightly suprised this works on non-staging buffers, either the image to buffer handles converting it to VK_IMAGE_TILING_LINEAR 
//   or VK_IMAGE_TILING_OPTIMAL doesn't differ for me
// - this strategy sounds better if you're doing itrepeatedly
//   https://stackoverflow.com/questions/40574668/how-to-update-texture-for-every-frame-in-vulkan
void* VulkanTexture::Map(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, Queue* queue, const MapType mapType, UINT* rowPitch, UINT* depthPitch)
{
    void* returnBuffer = nullptr;

    assertm(m_mapType == MapType_None, "texture already mapped");
    //assertm(gVulkan.m_copyCommandBuffer, "map outside render not currently supported");

    size_t bufferIndex = (m_stagingBuffers.size() == 1) ? 0 : gVulkan.m_acquiredImageIndex;
    Buffer& buffer = m_stagingBuffers[bufferIndex];

    switch (mapType)
    {
    case MapType::MapType_Read:
        {
            assert(GetType() == Texture::StagingRead);

            #if 0
            // transition the image for reading
            CommandBufferBlock cmdBlock(commandBuffer, queue);

            VkImageLayout srcLayout;
            if (m_isExclusivelyStagingTexture)
                srcLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            else
                srcLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

            image.TransitionImageLayout(
                cmdBlock.Get(),
                image.m_layers,
                image.m_mipLevels,
                image.m_format,
                srcLayout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                VK_IMAGE_ASPECT_COLOR_BIT);

            // copy the image to our staging buffer
            m_staging.InitBase(logicalDevice, image.m_size, VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            m_staging.SetDebugName(logicalDevice, "MapReadStaging");

            VkBufferImageCopy bufferImageCopy;
            image.PopulateBufferImageCopy(bufferImageCopy);

            vkCmdCopyImageToBuffer(
                cmdBlock.Get(),
                image.m_vkImage,
                VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                m_staging.m_vkBuffer,
                1,
                &bufferImageCopy);

            returnBuffer = m_staging.Map(logicalDevice, 0, image.m_size);

            // transition back to shader_read
            if (m_isExclusivelyStagingTexture == false)
            {
                image.TransitionImageLayout(
                    cmdBlock.Get(),
                    image.m_layers,
                    image.m_mipLevels,
                    image.m_format,
                    VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                    VK_IMAGE_ASPECT_COLOR_BIT);
            }
            #else
            // staging buffers should always be mappable, so above logic isn't necessary
            returnBuffer = buffer.Map(logicalDevice, 0, buffer.GetSize());
            #endif
        }
        break;

    case MapType::MapType_Write:
        {
            assert(GetType() == Texture::StagingWrite);
            returnBuffer = buffer.Map(logicalDevice, 0, buffer.GetSize());
        }
        break;

    default:
        assertm(false, "invalid mapType");
    }

    *rowPitch = GetWidth() * (UINT)gVulkan.GetBytesPerPixel(m_stagingFormat);
    *depthPitch = *rowPitch * GetHeight();

    m_mapType = mapType;

    return returnBuffer;
}

void VulkanTexture::Unmap(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, Queue* queue)
{
    switch (m_mapType)
    {
    case MapType_Read:
        #if 0
        m_staging.Unmap(logicalDevice);
        m_staging.Done(logicalDevice);
        #endif
        break;

    case MapType_Write:
        {
            #if 1
            size_t bufferIndex = (m_stagingBuffers.size() == 1) ? 0 : gVulkan.m_acquiredImageIndex;
            Buffer& buffer = m_stagingBuffers[bufferIndex];

            buffer.Unmap(logicalDevice);
            #else       
            m_staging.Unmap(logicalDevice);

            size_t imageIndex = (m_images.size() == 1) ? 0 : gVulkan.m_acquiredImageIndex;
            Image& image = m_images[imageIndex];

            //CommandBufferBlock cmdBlock(commandBuffer, queue); << nb. we write directly to the supplied command buffer. obvs only works if currently rendering

            // transition for write
            image.TransitionImageLayout(
                /*cmdBlock.Get()*/commandBuffer->Get(),
                image.m_layers, image.m_mipLevels, image.m_format,
                VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,   // nb. only tested in map() from within a RenderPass
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                VK_IMAGE_ASPECT_COLOR_BIT);

            // copy staging buffer to image
            VkBufferImageCopy bufferImageCopy;
            image.PopulateBufferImageCopy(bufferImageCopy);

            vkCmdCopyBufferToImage(
                /*cmdBlock.Get()*/commandBuffer->Get(),
                m_staging.m_vkBuffer,
                image.m_vkImage,
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                1,
                &bufferImageCopy);

            // transition back
            image.TransitionImageLayout(
                /*cmdBlock.Get()*/commandBuffer->Get(),
                image.m_layers, image.m_mipLevels, image.m_format,
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,   // nb. only tested in map() from within a RenderPass
                VK_IMAGE_ASPECT_COLOR_BIT);

            m_staging.Done(logicalDevice);
            #endif
        }
        break;

    default:
        assertm(false, "invalid map type");
    }

    m_mapType = MapType_None;
}

// [static]
void VulkanTexture::Copy(VulkanTexture* deviceSrcTexture, VulkanTexture* deviceDstTexture, const bool immediate)
{
    CommandBufferBlock* cmdBlock = nullptr;
    VkCommandBuffer vkCmdBuffer;
    if (immediate)
    {
        cmdBlock = new CommandBufferBlock(gVulkan.m_tempCommandBuffer, gVulkan.m_logicalDevice.GetQueue());
        vkCmdBuffer = cmdBlock->Get();
    }
    else if (gVulkan.m_copyCommandBuffer)
    {
        // in a render pass, use the copy queue
        vkCmdBuffer = gVulkan.m_copyCommandBuffer->Get(); 
    }
    else
    {
        // not sure this actually makes sense any more, copied from old CopyCurrentSwapIndexToStaging() code
        assert(false);
        vkCmdBuffer = gVulkan.m_currCommandBuffer->Get();
    }

    CopyInternal(deviceSrcTexture, deviceDstTexture, vkCmdBuffer);

    if (immediate)
        delete cmdBlock;
}

// [static]
void VulkanTexture::CopyInternal(VulkanTexture* deviceSrcTexture, VulkanTexture* deviceDstTexture, VkCommandBuffer vkCmdBuffer)
{
#if 1
#ifdef USE_BUFFER_PER_SWAP_INDEX
    const size_t swapIndex = gVulkan.m_acquiredImageIndex;
#else
    const size_t swapIndex = 0;
#endif

    // copy standard texture so we can cpu read it
    if (deviceSrcTexture->GetType() == Texture::Type::Texture2D && deviceDstTexture->GetType() == Texture::Type::StagingRead)
    {
        assert(deviceSrcTexture->GetNumImages() == deviceDstTexture->GetNumStagingBuffers());

        const Image& srcImage = deviceSrcTexture->GetImage(swapIndex);
        Buffer& dstBuffer = deviceDstTexture->GetStagingBuffer(swapIndex);

        VkImageLayout newImageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        #ifdef VK_ALL_TEXTURES_START_UNDEFINED
        VkImageLayout oldImageLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        #else
        VkImageLayout oldImageLayout = newImageLayout;
        #endif

        // transition srcImage to TRANSFER_SRC_OPTIMAL (for reading)
        srcImage.TransitionImageLayout(vkCmdBuffer,
            srcImage.m_layers,
            srcImage.m_mipLevels,
            srcImage.m_format,
            oldImageLayout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
            VK_IMAGE_ASPECT_COLOR_BIT);

        // copy image to staging buffer
        VkBufferImageCopy bufferImageCopy;
        srcImage.PopulateBufferImageCopy(bufferImageCopy);

        vkCmdCopyImageToBuffer(
            vkCmdBuffer,
            srcImage.m_vkImage, // TODO: add Get() accessor for consistency between Image and Buffer?
            VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
            dstBuffer.Get(),
            1,
            &bufferImageCopy);

        // transition back
        srcImage.TransitionImageLayout(
            vkCmdBuffer,
            srcImage.m_layers, srcImage.m_mipLevels, srcImage.m_format,
            VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
            newImageLayout,
            VK_IMAGE_ASPECT_COLOR_BIT);
    }
    // StagingWrite to RenderTarget (ie. copy cpu written data to a render target)
    // could also work for Texture2D very easily, just layout differs
    else if (deviceSrcTexture->GetType() == Texture::Type::StagingWrite && deviceDstTexture->GetType() == Texture::Type::RenderTarget) 
    {
        assert(deviceSrcTexture->GetNumStagingBuffers() == deviceDstTexture->GetNumImages());

        // copy buffer to image
        Buffer& srcBuffer = deviceSrcTexture->GetStagingBuffer(swapIndex);
        Image& dstImage = const_cast<Image&>(deviceDstTexture->GetImage(swapIndex)); // naughty const_cast

        VkImageLayout newImageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL; // nb. only tested in map() from within a RenderPass
        #ifdef VK_ALL_TEXTURES_START_UNDEFINED
        VkImageLayout oldImageLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        #else
        VkImageLayout oldImageLayout = newImageLayout;
        #endif

        // transition dstTexture to TRANSFER_DST_OPTIMAL (for writing)
        dstImage.TransitionImageLayout(
            vkCmdBuffer,
            dstImage.m_layers,
            dstImage.m_mipLevels,
            dstImage.m_format,
            oldImageLayout, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            VK_IMAGE_ASPECT_COLOR_BIT);

        // copy staging buffer to image
        VkBufferImageCopy bufferImageCopy;
        dstImage.PopulateBufferImageCopy(bufferImageCopy);

        vkCmdCopyBufferToImage(
            vkCmdBuffer,
            srcBuffer.Get(),
            dstImage.m_vkImage,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            1,
            &bufferImageCopy);

        // transition back
        dstImage.TransitionImageLayout(
            vkCmdBuffer,
            dstImage.m_layers, dstImage.m_mipLevels, dstImage.m_format,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            newImageLayout,
            VK_IMAGE_ASPECT_COLOR_BIT);
    }
    else
    {
        assert(deviceSrcTexture->m_images.size() == deviceDstTexture->m_images.size());

        assertm(false, "currently unsupported"); // probably a VkImageCopy
    }
#else
    for (size_t swapIndex = 0; swapIndex < deviceSrcTexture->m_images.size(); ++swapIndex)
    {
        Image& srcImage = deviceSrcTexture->m_images[swapIndex];
        Image& dstImage = deviceDstTexture->m_images[swapIndex];

        CopyImage(srcImage, dstImage, true);
    }
#endif
}

#if 0
void VulkanTexture::CopyCurrentSwapIndexToStaging(VulkanTexture* deviceSrcTexture, VulkanTexture* deviceDstTexture, bool immediate)
{
    assert(deviceDstTexture->m_images.size() == 1);

    Image& srcImage = deviceSrcTexture->m_images[gVulkan.m_acquiredImageIndex];
    Image& dstImage = deviceDstTexture->m_images[0];

    CommandBufferBlock* cmdBlock = nullptr;
    VkCommandBuffer vkCmdBuffer;
    if (immediate)
    {
        cmdBlock = new CommandBufferBlock(gVulkan.m_tempCommandBuffer, gVulkan.m_logicalDevice.GetQueue());
        vkCmdBuffer = cmdBlock->Get();
    }
    else
        vkCmdBuffer = gVulkan.m_currCommandBuffer->Get();

    Copy()

    if (immediate)
        delete cmdBlock;

    //CopyImage(srcImage, dstImage, immediate);
}

void VulkanTexture::CopyImage(Image& srcImage, Image& dstImage/*TODO: should be api*/, const bool immediate)
{
#if 1
    assertm(false, "legacy");
#else
    VkImageCopy imageCopy = { 0 };
    imageCopy.srcSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    imageCopy.srcSubresource.layerCount = srcImage.m_layers;
    imageCopy.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    imageCopy.dstSubresource.layerCount = dstImage.m_layers;
    imageCopy.extent.width = srcImage.m_width;
    imageCopy.extent.height = srcImage.m_height;
    imageCopy.extent.depth = 1; // TODO: 3d images

    CommandBufferBlock* cmdBlock = nullptr;
    VkCommandBuffer vkCmdBuffer;
    if (immediate)
    {
        cmdBlock = new CommandBufferBlock(gVulkan.m_tempCommandBuffer, gVulkan.m_logicalDevice.GetQueue());
        vkCmdBuffer = cmdBlock->Get();
    }
    else
        vkCmdBuffer = gVulkan.m_currCommandBuffer->Get();

    // transition dstTexture to TRANSFER_DST_OPTIMAL (for writing)
    dstImage.TransitionImageLayout(
        vkCmdBuffer,
        dstImage.m_layers,
        dstImage.m_mipLevels,
        dstImage.m_format,
        VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        VK_IMAGE_ASPECT_COLOR_BIT);

    // transition srcTexture to TRANSFER_SRC_OPTIMAL (for reading)
    srcImage.TransitionImageLayout(
        vkCmdBuffer,
        srcImage.m_layers,
        srcImage.m_mipLevels,
        srcImage.m_format,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        VK_IMAGE_ASPECT_COLOR_BIT);

    // copy from dest to source
    vkCmdCopyImage(
        vkCmdBuffer,
        srcImage.m_vkImage,
        VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        dstImage.m_vkImage,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        1, &imageCopy);

    // finally transition source back to SHADER_READ_ONLY_OPTIMAL
    srcImage.TransitionImageLayout(
        vkCmdBuffer,
        1,
        srcImage.m_mipLevels,
        srcImage.m_format,
        VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_IMAGE_ASPECT_COLOR_BIT);

    if (immediate)
        delete cmdBlock;
#endif
}
#endif

void VulkanTexture::InternalClear(LogicalDevice* logicalDevice, bool free)
{
    if (free)
    {
        for (Image& image : m_images)
            image.Done(logicalDevice);

        for (ImageView& imageView : m_rImageViews)
            imageView.Done(logicalDevice->GetDevice());

        for (ImageView& imageView : m_wImageViews)
            imageView.Done(logicalDevice->GetDevice());
    }

    m_images.clear();
    m_rImageViews.clear();
    m_wImageViews.clear();
}

void VulkanTexture::CopyImagesFrom(VulkanTexture* other)
{
#ifdef USE_BUFFER_PER_SWAP_INDEX
    for (size_t swapIndex = 0; swapIndex < gVulkan.m_swapChain.GetNum(); ++swapIndex)
#else
    const size_t swapIndex = 0;
    assert(m_images.size() == other->m_images.size());
#endif
    {
        m_images[swapIndex]         = other->m_images[swapIndex];
        m_rImageViews[swapIndex]    = other->m_rImageViews[swapIndex];
        m_wImageViews[swapIndex]    = other->m_wImageViews[swapIndex];
    }
}

VkImageLayout VulkanTexture::StaticTextureLayoutToVkLayout(TextureLayout textureLayout, bool isDepthStencil, bool forceUndefined)
{
#ifdef VK_ALL_TEXTURES_START_UNDEFINED
    if (forceUndefined)
        return VK_IMAGE_LAYOUT_UNDEFINED;
#endif

    if (isDepthStencil)
    {
        switch (textureLayout)
        {
        case TextureLayout_Read:
            return VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;

        case TextureLayout_Write:
            return VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

        case TextureLayout_ReadWrite:
            return VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_STENCIL_ATTACHMENT_OPTIMAL_KHR;
        }
    }
    else
    {
        switch (textureLayout)
        {
        case TextureLayout_Read:
            return VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

        case TextureLayout_Write:
            return VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        }
    }

    assert(false);
    return VK_IMAGE_LAYOUT_UNDEFINED;
}
