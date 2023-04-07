#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanTexture.h"
#include "RenderAPI/Vulkan/Derived/VulkanRenderPass.h" // for VK_STRICT_INITIAL_LAYOUT
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/VulkanDebug.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/DeviceOptions.h"

//#define FORCE_FLOAT_TEXTURES

VulkanTexture* VulkanTexture::CreateFromFile(const TextureSetup& setup)
{
    VkImageCreateFlagBits flags;
    if (setup.m_isCubeMap)
        flags = VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;
    else
        flags = (VkImageCreateFlagBits)0;

    Image image;
    image.InitFromFile(&gVulkan.m_logicalDevice, gVulkan.m_tempCommandBuffer, setup.m_name.c_str(), setup.m_filenames, flags, setup.m_allowMapRead, setup.m_forceLinear, true);

    uint textureFlags = 0;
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
    default:
        break;
    }

    std::vector<Image> images;
    images.push_back(image);

    return new VulkanTexture(
        setup.m_name, image.m_width, image.m_height, 1, image.m_mipLevels, image.m_numLayers, setup.m_isCubeMap ? Texture::CubeMap : Texture::Texture2D, textureFlags,
        VK_IMAGE_ASPECT_COLOR_BIT, images, num_DeviceRenderTargetFormat, false, false);
}

VulkanTexture* VulkanTexture::CreateRenderTarget(const std::string& name, const unsigned int width, const unsigned int height, const unsigned int depth, const unsigned int numMips, const unsigned int numLayers, DeviceRenderTargetFormat format, const bool isDynamic)
{
    VkFormat vkFormat;
    bool isMono = IsMono(format);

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
    case DeviceRenderTargetFormat_RG_U8_Linear:
        vkFormat = VK_FORMAT_R8G8_UNORM;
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

    std::vector<Image> images;
    {
        #ifdef VK_STRICT_INITIAL_LAYOUT
        CommandBufferBlock cmdBlock(gVulkan.m_tempCommandBuffer, gVulkan.GetQueue());
        #endif

        #ifdef USE_BUFFER_PER_SWAP_INDEX
        for (size_t swapIndex = 0; swapIndex < gVulkan.m_swapChain.GetNum(); ++swapIndex)
        #else
        size_t numImagesToCreate = isDynamic ? gVulkan.m_swapChain.GetNum() : 1;
        for (size_t swapIndex = 0; swapIndex < numImagesToCreate; ++swapIndex)
        #endif
        {
            Image image;
            image.Init(
                &gVulkan.m_logicalDevice,
                name.c_str(),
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

            images.push_back(image);
        }
    }

    uint textureFlags = 0;
    if (VulkanTexture::NeedsSwizzle(format))
        textureFlags |= Texture::Flag_HasSwizzle;
    if (isDynamic)
        textureFlags |= Texture::Flag_Dynamic;

    return new VulkanTexture(
        name, width, height, depth, numMips, numLayers, Texture::RenderTarget, textureFlags,
        VK_IMAGE_ASPECT_COLOR_BIT, images, format, isMono, false);
}

VulkanTexture* VulkanTexture::CreateDepthBuffer(const std::string& name, const unsigned int width, const unsigned int height, const unsigned int numMips, const unsigned int numLayers)
{
    VkImageAspectFlagBits aspectFlags = (VkImageAspectFlagBits)(VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT);

    Image image;
    image.InitDepthBuffer(
        &gVulkan.m_logicalDevice,
        name.c_str(),
        width,
        height,
        numMips,
        numLayers,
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

    std::vector<Image> images;
    images.push_back(image);

    return new VulkanTexture(name, width, height, 1, numMips, numLayers, Texture::DepthBuffer, Texture::Flag_None, aspectFlags, images, num_DeviceRenderTargetFormat, false, false);
}

// note: since this is for the back buffer (not any other render target), we must create an image per swapChain.GetNum()
VulkanTexture* VulkanTexture::CreateBackBufferRenderTarget(const std::string& name, const SwapChain& swapChain)
{
    const std::vector<SwapChain::SwapIndexData> swapIndexData = swapChain.GetSwapIndexData();
    VkDevice logicalDevice = gVulkan.GetVkDevice();

    std::vector<Image> images;
    images.resize(swapChain.GetNum());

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
            images[swapIndex].m_vkImage = swapIndexData[swapIndex].m_vkSwapChainImage;
            images[swapIndex].InitNonVk(
                &gVulkan.m_logicalDevice,
                "swapchain",
                swapChain.GetExtent().width, swapChain.GetExtent().height,
                1, 1, 1, swapChain.GetFormat());

#if 0 // TODO: possibly create these in advance
            m_SRVs[swapIndex].Init(logicalDevice, m_images[swapIndex].m_vkImage, VK_IMAGE_VIEW_TYPE_2D, swapChain.GetFormat(), vkComponentMapping, VK_IMAGE_ASPECT_COLOR_BIT, 1, 1);
            m_RTVs[swapIndex].Init(logicalDevice, m_images[swapIndex].m_vkImage, VK_IMAGE_VIEW_TYPE_2D, swapChain.GetFormat(), vkComponentMapping, VK_IMAGE_ASPECT_COLOR_BIT, 1, 1);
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

    return new VulkanTexture(
        name, swapChain.GetExtent().width, swapChain.GetExtent().height, 1, 1, 1, Texture::RenderTarget, Texture::Flag_Present,
        VK_IMAGE_ASPECT_COLOR_BIT, images, DeviceRenderTargetFormat::DeviceRenderTargetFormat_BackBufferCompatible, false, true);
}

VulkanTexture* VulkanTexture::CreateStagingTexture(const std::string& name, const unsigned int width, const unsigned int height, const unsigned int depth, const unsigned int numMips, const unsigned int numLayers, Texture::Type textureType, DeviceRenderTargetFormat format, const VkFormat stagingFormat)
{
    std::vector<Image> nullImages;
    VulkanTexture* deviceTexture = new VulkanTexture(name, width, height, depth, numMips, numLayers, textureType, Texture::Flag_Dynamic, 
        VK_IMAGE_ASPECT_COLOR_BIT, nullImages, format, false, false);
    deviceTexture->m_stagingFormat = stagingFormat;
    return deviceTexture;
}

VulkanTexture::VulkanTexture(
    const std::string& name, uint width, uint height, uint depth, uint numMips, uint numLayers, Type type, uint flags,
    VkImageAspectFlags fullAspectMask, const std::vector<Image>& images, 
    DeviceRenderTargetFormat renderTargetFormat, bool isMono, bool targetsSwapChain)
    : Texture(name, width, height, depth, numMips, numLayers, type, flags)
    , m_images(images)
    , m_fullAspectMask(fullAspectMask)
    , m_isMono(isMono)
    , m_SRVs(this)
    , m_RTVs(this)
    , m_isExclusivelyStagingTexture(false)
    , m_mapType(MapType_None)
    , m_renderTargetFormat(renderTargetFormat)
    , m_targetsSwapChain(targetsSwapChain)
{
    TextureManager::Register(this);
}

VulkanTexture::~VulkanTexture()
{
    // TODO: consistency fail LogicalDevice vs vkLogicalDevice (edit: idk what this means)
    InternalClear(&gVulkan.m_logicalDevice, true);

    for (Buffer& buffer : m_stagingBuffers)
        buffer.Done(&gVulkan.m_logicalDevice);
    m_stagingBuffers.clear();
}

void VulkanTexture::InitImageView(
    const Image& image, const VkComponentMapping vkComponentMapping, VkImageAspectFlags vkAspectFlags, 
    const TextureViewData& viewData, ImageView& imageView) const
{
    uint32_t baseMip, numMips, baseLayer, numLayers;
    viewData.ParseToWildcard(baseMip, numMips, baseLayer, numLayers);

    VkImageViewType vkImageViewType;

    if (viewData.m_flags & TextureViewData::Flag_Force2D)
        vkImageViewType = VK_IMAGE_VIEW_TYPE_2D;
    else if (GetDepth() > 1)
    {
        assert(GetNumLayers() == 1);
        vkImageViewType = VK_IMAGE_VIEW_TYPE_3D;
    }
    else
    {
        if (GetType() == Texture::CubeMap)
            vkImageViewType = VK_IMAGE_VIEW_TYPE_CUBE;
        else if (numLayers > 1 && GetNumLayers() > 1)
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

        char objName[256];
        sprintf(objName, "%s-%sSRV", GetName().c_str(), (viewData.m_flags & TextureViewData::Flag_StencilRead) ? "Stencil" : "");
        VulkanDebug::SetObjectName(VK_OBJECT_TYPE_IMAGE_VIEW, (uint64_t)imageView.m_vkImageView, objName);

        srv->m_array.push_back(imageView); // resize() and back() instead?
    }
}

void VulkanTexture::CreateTextureViewResource(const TextureViewData& viewData, RTV* rtv)
{
    VkComponentMapping vkComponentMapping = { VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY }; // TODO:

    for (Image& image : m_images)
    {
        ImageView imageView;
        InitImageView(image, vkComponentMapping, m_fullAspectMask, viewData, imageView);

        char objName[256];
        sprintf(objName, "%s-RTV", GetName().c_str());
        VulkanDebug::SetObjectName(VK_OBJECT_TYPE_IMAGE_VIEW, (uint64_t)imageView.m_vkImageView, objName);

        rtv->m_array.push_back(imageView);
    }
}

void VulkanTexture::DestroyTextureViewResource(SRV& srv)
{
    for (ImageView& imageView : srv.m_array)
        imageView.Done(gVulkan.m_logicalDevice.GetDevice());
}

void VulkanTexture::DestroyTextureViewResource(RTV& rtv)
{
    for (ImageView& imageView : rtv.m_array)
        imageView.Done(gVulkan.m_logicalDevice.GetDevice());
}

bool VulkanTexture::IsMono(DeviceRenderTargetFormat format)
{
    switch (format)
    {
    case DeviceRenderTargetFormat_R_Float:
    case DeviceRenderTargetFormat_R_U8_Linear:
        return true;
    default:
        break;
    }

    return false;
}

// - if this is being done frequently, you may want to cache the staging buffer
// - slightly suprised this works on non-staging buffers, either the image to buffer handles converting it to VK_IMAGE_TILING_LINEAR 
//   or VK_IMAGE_TILING_OPTIMAL doesn't differ for me
// - this strategy sounds better if you're doing itrepeatedly
//   https://stackoverflow.com/questions/40574668/how-to-update-texture-for-every-frame-in-vulkan
void* VulkanTexture::Map(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, Queue* queue, const MapType mapType, uint* rowPitch, uint* depthPitch)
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

    *rowPitch = GetWidth() * (uint)gVulkan.GetBytesPerPixel(m_stagingFormat);
    *depthPitch = *rowPitch * GetHeight();

    m_mapType = mapType;

    return returnBuffer;
}

void VulkanTexture::Unmap(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, Queue* queue)
{
    switch (m_mapType)
    {
    case MapType_Read:
        // TODO: come back to this...
        // fall through: not certain this is correct, but it's more correct than the assert ;P

        //assertm(false, "test me - this code looks weird!");
        //#if 0
        //m_staging.Unmap(logicalDevice);
        //m_staging.Done(logicalDevice);
        //#endif
        //break;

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
    const size_t srcSwapIndex = gVulkan.m_acquiredImageIndex;
    const size_t dstSwapIndex = gVulkan.m_acquiredImageIndex;
#else
    const size_t srcSwapIndex = deviceSrcTexture->IsDynamic() ? gVulkan.m_acquiredImageIndex : 0;
    const size_t dstSwapIndex = deviceDstTexture->IsDynamic() ? gVulkan.m_acquiredImageIndex : 0;
#endif

    // copy standard texture so we can cpu read it
    if (deviceSrcTexture->GetType() == Texture::Type::Texture2D && deviceDstTexture->GetType() == Texture::Type::StagingRead)
    {
        assert(deviceSrcTexture->GetNumImages() == deviceDstTexture->GetNumStagingBuffers());

        Image& srcImage = const_cast<Image&>(deviceSrcTexture->GetImage(srcSwapIndex));
        Buffer& dstBuffer = deviceDstTexture->GetStagingBuffer(dstSwapIndex);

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
        Buffer& srcBuffer = deviceSrcTexture->GetStagingBuffer(srcSwapIndex);
        Image& dstImage = const_cast<Image&>(deviceDstTexture->GetImage(dstSwapIndex)); // naughty const_cast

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

        m_SRVs.Release();
        m_RTVs.Release();
    }

    m_images.clear();
}

void VulkanTexture::CopyImagesFrom(VulkanTexture* other)
{
#ifdef USE_BUFFER_PER_SWAP_INDEX
    for (size_t swapIndex = 0; swapIndex < gVulkan.m_swapChain.GetNum(); ++swapIndex)
#else
    const size_t swapIndex = 0;
    assert(m_images.size() == other->m_images.size());
    for (size_t swapIndex = 0; swapIndex < m_images.size(); ++swapIndex)
#endif
    {
        m_images[swapIndex]         = other->m_images[swapIndex];

        // this is pretty hairy, will just have to try it and see what happens
        m_SRVs = other->m_SRVs;
        m_RTVs = other->m_RTVs;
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

        default:
            break;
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

        default:
            break;
        }
    }

    assert(false);
    return VK_IMAGE_LAYOUT_UNDEFINED;

#endif
}
