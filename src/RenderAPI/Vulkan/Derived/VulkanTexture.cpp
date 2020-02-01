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

VulkanTexture::VulkanTexture(const std::string& name, UINT width, UINT height, UINT depth, UINT numMips, UINT numLayers, Type type, UINT flags)
    : Texture(name, width, height, depth, numMips, numLayers, type, flags)
    , m_renderTargetFormat(num_DeviceRenderTargetFormat)
    , m_targetsSwapChain(false)
    , m_mapType(MapType_None)
    , m_rImageViews(this)
    , m_wImageViews(this)
    //, m_rStencilImageViews(this)
{
    m_images.reserve(MaxImages);
    /*m_rImageViews.reserve(MaxImages);
    m_wImageViews.reserve(MaxImages);
    m_rStencilImageViews.reserve(MaxImages);*/

    InternalClear(&gVulkan.m_logicalDevice, false);

    TextureManager::Register(this);
}

void VulkanTexture::Create(int layerCount, VkImageAspectFlags aspectMask, bool isMono, bool isExclusivelyStagingTexture)
{
#if 1
    m_fullAspectMask = aspectMask;
    m_isMono = isMono;
    m_isExclusivelyStagingTexture = isExclusivelyStagingTexture;
#else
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

            if (aspectMask == (VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT)) // (temp?) sanity check, only create for depth stencil textures so it will break on attempt to read otherwise
            {
                // nb. strip out depth aspect, clearly this is still very placeholder ImageView use
                ImageView rImageView;
                rImageView.Init(gVulkan.GetVkDevice(), image.m_vkImage, vkImageViewType, image.m_format, vkRComponentMapping, aspectMask & ~VK_IMAGE_ASPECT_DEPTH_BIT, layerCount, image.m_mipLevels);
                m_rStencilImageViews.push_back(rImageView);
            }

            {
                ImageView wImageView;
                wImageView.Init(gVulkan.GetVkDevice(), image.m_vkImage, vkImageViewType, image.m_format, vkWComponentMapping, aspectMask, layerCount, image.m_mipLevels);
                m_wImageViews.push_back(wImageView);
            }
        }
    }

    UpdateName();
#endif
}

void VulkanTexture::InitImageView(
    const Image& image, const VkComponentMapping vkComponentMapping, VkImageAspectFlags vkAspectFlags, 
    const TextureViewData& viewData, ImageView& imageView) const
{
    uint32_t baseMip, numMips, baseLayer, numLayers;
    viewData.ParseToWildcard(baseMip, numMips, baseLayer, numLayers);

    VkImageViewType vkImageViewType;

    if (GetDepth() > 1)
    {
        assert(GetNumLayers() == 1);
        vkImageViewType = VK_IMAGE_VIEW_TYPE_3D;
    }
    else
    {
        if (numLayers > 1 && GetNumLayers() > 1)
            vkImageViewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
        else
            vkImageViewType = VK_IMAGE_VIEW_TYPE_2D;
    }

    imageView.Init(
        gVulkan.GetVkDevice(), image.m_vkImage, vkImageViewType, image.m_format,
        vkComponentMapping, vkAspectFlags,
        baseMip, numMips, baseLayer, numLayers);
}

// hopefully these functions can be reworked to
// - share more code
// - be less longwinded

void VulkanTexture::CreateTextureViewResource(const TextureViewData& viewData, SRV* srv)
{
    VkComponentMapping vkComponentMapping;

    if (m_isMono)
    {
        vkComponentMapping.r = VK_COMPONENT_SWIZZLE_IDENTITY;
        vkComponentMapping.g = VK_COMPONENT_SWIZZLE_ZERO;
        vkComponentMapping.b = VK_COMPONENT_SWIZZLE_ZERO;
        vkComponentMapping.a = VK_COMPONENT_SWIZZLE_ZERO;
    }
    else
    {
        vkComponentMapping.r = VK_COMPONENT_SWIZZLE_IDENTITY;
        vkComponentMapping.g = VK_COMPONENT_SWIZZLE_IDENTITY;
        vkComponentMapping.b = VK_COMPONENT_SWIZZLE_IDENTITY;
        vkComponentMapping.a = VK_COMPONENT_SWIZZLE_IDENTITY;
    }

    VkImageAspectFlags vkAspectMask = m_fullAspectMask;

    if (viewData.m_flags & TextureViewData::Flag_StencilRead)
    {
        // nb. strip out depth aspect, clearly this is still very placeholder ImageView use
        vkAspectMask &= ~VK_IMAGE_ASPECT_DEPTH_BIT;
    }
    else
    {
        // default: strip out stencil aspect, if we specify a combined aspect it fails when we try to create a material to read from it (assumption: for depthstencil, we're reading depth)
        vkAspectMask &= ~VK_IMAGE_ASPECT_STENCIL_BIT;
    }

    for (Image& image : m_images)
    {
        
        ImageView imageView;
        InitImageView(image, vkComponentMapping, vkAspectMask, viewData, imageView);

        srv->m_array.push_back(imageView); // resize() and back() instead?
    }
}

/*void VulkanTexture::CreateTextureViewResource(const TextureViewData& viewData, StencilSRV* srv)
{
    VkComponentMapping vkComponentMapping = { VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_ZERO, VK_COMPONENT_SWIZZLE_ZERO, VK_COMPONENT_SWIZZLE_ZERO };

    assert(m_fullAspectMask == (VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT)); // (temp?) sanity check, only create for depth stencil textures so it will break on attempt to read otherwise

    for (Image& image : m_images)
    {
        // nb. strip out depth aspect, clearly this is still very placeholder ImageView use
        ImageView imageView;
        InitImageView(image, vkComponentMapping, m_fullAspectMask & ~VK_IMAGE_ASPECT_DEPTH_BIT, viewData, imageView);

        srv->m_array.push_back(imageView);
    }
}*/

void VulkanTexture::CreateTextureViewResource(const TextureViewData& viewData, RTV* rtv)
{
    VkComponentMapping vkComponentMapping = { VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY }; // TODO:

    for (Image& image : m_images)
    {
        ImageView imageView;
        InitImageView(image, vkComponentMapping, m_fullAspectMask, viewData, imageView);

        rtv->m_array.push_back(imageView);
    }
}

void VulkanTexture::DestroyTextureViewResource(SRV& srv)
{
    for (ImageView& imageView : srv.m_array)
        imageView.Done(gVulkan.m_logicalDevice.GetDevice());
}

/*void VulkanTexture::DestroyTextureViewResource(StencilSRV& srv)
{
    for (ImageView& imageView : srv.m_array)
        imageView.Done(gVulkan.m_logicalDevice.GetDevice());
}*/

void VulkanTexture::DestroyTextureViewResource(RTV& rtv)
{
    for (ImageView& imageView : rtv.m_array)
        imageView.Done(gVulkan.m_logicalDevice.GetDevice());
}

void VulkanTexture::CreateRenderTarget(const unsigned int width, const unsigned int height, const unsigned int depth, const unsigned int numMips, const unsigned int numLayers, DeviceRenderTargetFormat format)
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
        #ifdef DEVICE_USE_32BIT_FLOAT_TARGETS
        vkFormat = VK_FORMAT_R32G32B32A32_SFLOAT;
        #else
        vkFormat = VK_FORMAT_R16G16B16A16_SFLOAT;
        #endif
        break;
    case DeviceRenderTargetFormat_R_Float:
        #ifdef DEVICE_USE_32BIT_FLOAT_TARGETS
        vkFormat = VK_FORMAT_R32_SFLOAT;
        #else
        vkFormat = VK_FORMAT_R16_SFLOAT;
        #endif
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
                numMips,
                numLayers,
                vkFormat,
                VK_IMAGE_TILING_OPTIMAL,
                0,
                VkImageUsageFlagBits(VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT /*RenderPass needs:*/ | VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT /*TODO:only AdaptLum needs*/ | VK_IMAGE_USAGE_TRANSFER_SRC_BIT /*TODO:only mapWrite textures need*/ | VK_IMAGE_USAGE_TRANSFER_DST_BIT));

            #ifdef VK_STRICT_INITIAL_LAYOUT
            image.TransitionImageLayout(
                cmdBlock.Get(),
                numLayers, numMips,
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

#if 0
    assert(!m_images.size() && !m_rImageViews.size() && !m_wImageViews.size());

    m_images.resize(swapChain.GetNum());
    m_rImageViews.resize(swapChain.GetNum());
    m_wImageViews.resize(swapChain.GetNum());
#else
    assert(!m_images.size() && m_rImageViews.IsEmpty() && m_wImageViews.IsEmpty()/* && m_rStencilImageViews.IsEmpty()*/);
    m_images.resize(swapChain.GetNum());
#endif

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
            m_images[swapIndex].InitNonVk(
                "swapchain",
                swapChain.GetExtent().width, swapChain.GetExtent().height,
                1, 1, 1, swapChain.GetFormat());

#if 0 // TODO: possibly create these in advance
            m_rImageViews[swapIndex].Init(logicalDevice, m_images[swapIndex].m_vkImage, VK_IMAGE_VIEW_TYPE_2D, swapChain.GetFormat(), vkComponentMapping, VK_IMAGE_ASPECT_COLOR_BIT, 1, 1);
            m_wImageViews[swapIndex].Init(logicalDevice, m_images[swapIndex].m_vkImage, VK_IMAGE_VIEW_TYPE_2D, swapChain.GetFormat(), vkComponentMapping, VK_IMAGE_ASPECT_COLOR_BIT, 1, 1);
#endif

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

    Create(1, VK_IMAGE_VIEW_TYPE_2D, false, false);
}

VulkanTexture::~VulkanTexture()
{
    // TODO: consistency fail LogicalDevice vs vkLogicalDevice (edit: idk what this means)
    InternalClear(&gVulkan.m_logicalDevice, true);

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

#if 0 // TODO: reimplement in create functions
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

    for (ImageView& imageView : m_rStencilImageViews)
    {
        char objName[256];
        sprintf_s(objName, "%s-imageViewStencilR", texName);

        gVulkan.SetObjectName(VK_OBJECT_TYPE_IMAGE_VIEW, (uint64_t)imageView.m_vkImageView, objName);
    }
#endif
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

            // staging buffers should always be mappable, so above logic isn't necessary
            returnBuffer = buffer.Map(logicalDevice, 0, buffer.GetSize());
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
            size_t bufferIndex = (m_stagingBuffers.size() == 1) ? 0 : gVulkan.m_acquiredImageIndex;
            Buffer& buffer = m_stagingBuffers[bufferIndex];

            buffer.Unmap(logicalDevice);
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

        Image& srcImage = const_cast<Image&>(deviceSrcTexture->GetImage(swapIndex));
        Buffer& dstBuffer = deviceDstTexture->GetStagingBuffer(swapIndex);

        VkImageLayout newImageLayout = Image::DefaultReadLayout;
        #ifdef VK_ALL_TEXTURES_START_UNDEFINED
        VkImageLayout oldImageLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        #else
        VkImageLayout oldImageLayout = newImageLayout;
        #endif

        // transition srcImage to TRANSFER_SRC_OPTIMAL (for reading)
        srcImage.TransitionImageLayout(vkCmdBuffer,
            0, srcImage.m_mipLevels,
            0, srcImage.m_numLayers,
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
            0, srcImage.m_mipLevels,
            0, srcImage.m_numLayers,
            srcImage.m_format,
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
            0, dstImage.m_mipLevels,
            0, dstImage.m_numLayers,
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
            0, dstImage.m_mipLevels,
            0, dstImage.m_numLayers,
            dstImage.m_format,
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
    imageCopy.srcSubresource.layerCount = srcImage.m_numLayers;
    imageCopy.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    imageCopy.dstSubresource.layerCount = dstImage.m_numLayers;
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
        dstImage.m_numLayers,
        dstImage.m_mipLevels,
        dstImage.m_format,
        VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        VK_IMAGE_ASPECT_COLOR_BIT);

    // transition srcTexture to TRANSFER_SRC_OPTIMAL (for reading)
    srcImage.TransitionImageLayout(
        vkCmdBuffer,
        srcImage.m_numLayers,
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
        if (m_targetsSwapChain)
        {
            // SwapChain will delete images
        }
        else
        {
            for (Image& image : m_images)
                image.Done(logicalDevice);
        }

#if 0
        for (ImageView& imageView : m_rImageViews)
            imageView.Done(logicalDevice->GetDevice());

        for (ImageView& imageView : m_wImageViews)
            imageView.Done(logicalDevice->GetDevice());

        for (ImageView& imageView : m_rStencilImageViews)
            imageView.Done(logicalDevice->GetDevice());
#else
        m_rImageViews.Release();
        m_wImageViews.Release();
        //m_rStencilImageViews.Release();
#endif
    }

    m_images.clear();
#if 0
    m_rImageViews.clear();
    m_wImageViews.clear();
    m_rStencilImageViews.clear();
#endif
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
#if 0
        m_rImageViews[swapIndex]    = other->m_rImageViews[swapIndex];
        m_wImageViews[swapIndex]    = other->m_wImageViews[swapIndex];
        // m_rStencilImageViews? these may not exist
#else // this is pretty hairy, will just have to try it and see what happens
        m_rImageViews = other->m_rImageViews;
        m_wImageViews = other->m_wImageViews;
        //m_rStencilImageViews = other->m_rStencilImageViews;
#endif
    }
}

VkImageLayout VulkanTexture::StaticTextureLayoutToVkLayout(TextureLayout textureLayout, bool isDepthStencil, bool forceUndefined)
{
#ifdef VK_ALL_TEXTURES_START_UNDEFINED
    if (forceUndefined)
        return VK_IMAGE_LAYOUT_UNDEFINED;
#endif

#ifdef IMAGE_FORCE_GENERAL
    return VK_IMAGE_LAYOUT_GENERAL;
#else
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

#endif
}
