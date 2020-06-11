#include "stdafx.h"
#include "Image.h"
#include "Buffer.h"
#include "LogicalDevice.h"
#include "CommandBuffer.h"
#include "DeferredDestroy.h"
#include "RenderAPI/Core/ImageLoader/ImageArrayLoader.h" // strictly an abstraction fail too, albeit a less dependant one
#ifdef ANDROID
// TODO: fix me
// hacking around and an abstraction fail on USE_SRGB 
#else
#include "RenderAPI/DeviceOptions.h" // TODO: strictly this is an abstraction fail, Abstraction/ is supposed to be self-contained
#endif
#include "System/Log.h" // TODO: another abstraction fail

// TODO: don't understand why this is necessary, but without it renderdoc reports not all the mips have been transitioned for all layers
// for now, i'm happy the error has gone :P
#define TRANSITION_LAYERS_INDIVIDUALLY

void Image::InitFromFile(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, const char* name, const std::vector<std::string>& filenames, VkImageCreateFlags flags, bool allowRead, bool forceLinear, bool generateMips)
{
    VkDevice vkLogicalDevice = logicalDevice->GetDevice();
    Queue* queue = logicalDevice->GetQueue();

    assert(filenames.size());

    //if (filenames[0] == "textures/sponza_curtain_blue_diff.DDS")
    //    Log("plap\n");

    ImageArrayLoader arrayLoader(filenames);
    ImageLoader::LoadResult& imageResult = arrayLoader.imageResult;

    VkFormat vkFormat;
    switch (imageResult.format)
    {
    case ImageLoader::R8G8B8A8_UNORM:           vkFormat = VK_FORMAT_R8G8B8A8_UNORM;            break;
    case ImageLoader::R8G8B8A8_SNORM:           vkFormat = VK_FORMAT_R8G8B8A8_SNORM;            break;
    case ImageLoader::BC1_RGBA_UNORM_BLOCK:     vkFormat = VK_FORMAT_BC1_RGBA_UNORM_BLOCK;      break;
    case ImageLoader::BC3_UNORM_BLOCK:          vkFormat = VK_FORMAT_BC3_UNORM_BLOCK;           break;
    case ImageLoader::BC4_UNORM_BLOCK:          vkFormat = VK_FORMAT_BC4_UNORM_BLOCK;           break;
    case ImageLoader::BC7_UNORM_BLOCK:          vkFormat = VK_FORMAT_BC7_UNORM_BLOCK;           break;
    default: assert(false);
    }

    if (generateMips)
        generateMips = (imageResult.numMips == 1 && imageResult.IsCompressed() == false); // The format features of dstImage must contain VK_FORMAT_FEATURE_BLIT_DST_BIT. 

    uint32_t mipLevels = generateMips ? imageResult.maxMips : imageResult.numMips;

    // copy to staging buffer
    Buffer staging;
    {
        staging.InitCopy(logicalDevice, name, arrayLoader.allPixels, arrayLoader.allPixelsSize,
            VK_BUFFER_USAGE_TRANSFER_SRC_BIT, HeapType_Staging);
    }

    //
#ifdef USE_SRGB
    if (forceLinear)
        ;
    else
    {
        switch (vkFormat)
        {
        case VK_FORMAT_R8G8B8A8_UNORM:
            vkFormat = VK_FORMAT_R8G8B8A8_SRGB;
            break;
        case VK_FORMAT_BC1_RGBA_UNORM_BLOCK:
            vkFormat = VK_FORMAT_BC1_RGBA_SRGB_BLOCK;
            break;
        case VK_FORMAT_BC3_UNORM_BLOCK:
            vkFormat = VK_FORMAT_BC3_SRGB_BLOCK;
            break;
        case VK_FORMAT_BC4_UNORM_BLOCK:
            vkFormat = VK_FORMAT_BC4_UNORM_BLOCK;
            break;
        case VK_FORMAT_BC7_UNORM_BLOCK:
            vkFormat = VK_FORMAT_BC7_SRGB_BLOCK;
            break;
        default:
            assert(false);
        }
    }
#endif

    // create vkImage
    uint32_t usageFlags = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    if (allowRead || generateMips)
        usageFlags |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    Init(
        logicalDevice, 
        name,
        imageResult.width, 
        imageResult.height, 
        1,
        mipLevels,
        (uint32_t)filenames.size(),
        vkFormat,
        VK_IMAGE_TILING_OPTIMAL, // we could use TextureSetup.m_forceLinear here to force VK_IMAGE_TILING_LINEAR
        flags,
        VkImageUsageFlagBits(usageFlags)); // is a target and will also be sampled)

    // transition image to optimal layout for a destination
    {
        CommandBufferBlock cmdBlock(commandBuffer, queue);

        TransitionImageLayout(commandBuffer->Get(), 
            0, mipLevels,
            0, (uint32_t)filenames.size(), 
            vkFormat, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT);
    }

    // copy the buffer to the image
    {
        CommandBufferBlock cmdBlock(commandBuffer, queue);

        VkBufferImageCopy region;
        PopulateBufferImageCopy(region);

        region.imageSubresource.layerCount = 1;

        size_t fileOffset = 0;
        for (uint32_t a = 0; a < m_numLayers; ++a)
        {
            region.imageSubresource.baseArrayLayer = a;

            for (uint32_t m = 0; m < imageResult.numMips; ++m)
            {
                region.imageExtent.width  = imageResult.mipData[m].width;
                region.imageExtent.height = imageResult.mipData[m].height;
                region.bufferOffset       = imageResult.mipData[m].offset + fileOffset;

                region.imageSubresource.mipLevel = m;

                vkCmdCopyBufferToImage(
                    commandBuffer->Get(),
                    staging.m_vkBuffer,
                    m_vkImage,
                    VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                    1,
                    &region);
            }

            fileOffset += imageResult.allMipsSize;
        }
    }

    if (generateMips)
    {
        GenerateMipMaps(queue, commandBuffer, arrayLoader);
    }
    else
    {
        // transition image to optimal layout for a shader to read from
        CommandBufferBlock cmdBlock(commandBuffer, queue);
        TransitionImageLayout(commandBuffer->Get(), 
            0, mipLevels,
            0, (uint32_t)filenames.size(),
            vkFormat, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, DefaultReadLayout, VK_IMAGE_ASPECT_COLOR_BIT);
    }

    // free the staging buffer
    staging.Done(logicalDevice);
}

void Image::InitDepthBuffer(LogicalDevice* logicalDevice, const char* name, uint32_t width, uint32_t height, VkImageUsageFlagBits usage)
{
    Init(logicalDevice, name, width, height, 1, 1, 1, sDepthFormat, VK_IMAGE_TILING_OPTIMAL, 0, usage);
}

void Image::Init(LogicalDevice* logicalDevice, const char* name, uint32_t width, uint32_t height, uint32_t depth, uint32_t mipLevels, uint32_t arrayLayers, VkFormat format, VkImageTiling tiling, VkImageCreateFlags flags, VkImageUsageFlagBits usage)
{
    VkDevice vkLogicalDevice = logicalDevice->GetDevice();

    VkImageCreateInfo imageInfo = {};
    imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    imageInfo.imageType = (depth > 1) ? VK_IMAGE_TYPE_3D : VK_IMAGE_TYPE_2D;
    imageInfo.extent.width = width;
    imageInfo.extent.height = height;
    imageInfo.extent.depth = depth;
    imageInfo.mipLevels = mipLevels;
    imageInfo.arrayLayers = arrayLayers;

    imageInfo.format = format;
    imageInfo.tiling = tiling; //VK_IMAGE_TILING_OPTIMAL; // or VK_IMAGE_TILING_LINEAR for (more conventional) row-major order
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED; // upload will discard pixels, alt: VK_IMAGE_LAYOUT_PREINITIALIZED (partial uploads)
    imageInfo.usage = usage;
    imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE; // single queue family usage
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT; // no multisample
    imageInfo.flags = flags; // eg. sparse

#ifndef NDEBUG
    // debug: look up the supported details (note all the paramters involved here)
    VkPhysicalDevice vkPhysicalDevice = logicalDevice->GetPhysicalDevice();
    VkImageFormatProperties supportedImageProperties;
    VK_CHECK(vkGetPhysicalDeviceImageFormatProperties(vkPhysicalDevice, format, imageInfo.imageType, tiling, usage, flags, &supportedImageProperties));
#endif

    VK_CHECK(vkCreateImage(vkLogicalDevice, &imageInfo, nullptr, &m_vkImage));

    //Log("create image %x %s\n", m_vkImage, name);

    // request requirements for IMAGE
    VkMemoryRequirements memRequirements;
    vkGetImageMemoryRequirements(vkLogicalDevice, m_vkImage, &memRequirements);

    // allocate to m_image.memory
    m_vkMemory = logicalDevice->Alloc(memRequirements, HeapType_Device, name);

    // bind the image to the memory
    vkBindImageMemory(vkLogicalDevice, m_vkImage, m_vkMemory, 0);

    // set members
    m_size = memRequirements.size; // is this actually right?
    InitNonVk(logicalDevice, name, width, height, depth, arrayLayers, mipLevels, format);
}

void Image::InitNonVk(LogicalDevice* logicalDevice, const char* name, uint32_t width, uint32_t height, uint32_t depth, uint32_t arrayLayers, uint32_t mipLevels, VkFormat format)
{
    SetName(logicalDevice, name);

    m_width = width;
    m_height = height;
    m_depth = depth;
    m_numLayers = arrayLayers;
    m_mipLevels = mipLevels;
    m_format = format;

    assert(!m_subresourceState);
    size_t numSubresourceState = GetNumSubresourceState();
    m_subresourceState = new SubresourceState[numSubresourceState];
    for (SubresourceState* sub = m_subresourceState; sub < m_subresourceState + numSubresourceState; ++sub)
        sub->m_imageLayout = VK_IMAGE_LAYOUT_UNDEFINED; // matches imageInfo.initialLayout in Image::Init()
}

void Image::Done(LogicalDevice* logicalDevice)
{
    // roughly as per Buffer.Done
    DeferredDestroy::Destroy(m_vkImage);
    DeferredDestroy::Destroy(m_vkMemory);
}

void Image::SetName(LogicalDevice* logicalDevice, const char* name)
{
    m_name = name;

    char objName[256];
    sprintf_s(objName, "%s-image", name);

    logicalDevice->SetObjectName(VK_OBJECT_TYPE_IMAGE, (uint64_t)m_vkImage, objName);

    if (m_vkMemory) // null for backbuffer
    {
        sprintf_s(objName, "%s-buffer", name);
        logicalDevice->SetObjectName(VK_OBJECT_TYPE_DEVICE_MEMORY, (uint64_t)m_vkMemory, objName);
    }
}

void Image::PopulateBufferImageCopy(VkBufferImageCopy& region) const
{
    memset(&region, 0, sizeof(region));

    region.bufferOffset = 0;		// start offset
    region.bufferRowLength = 0;		// no padding after each row
    region.bufferImageHeight = 0;	// no padding after each image

    region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    region.imageSubresource.mipLevel = 0;
    region.imageSubresource.baseArrayLayer = 0;
    region.imageSubresource.layerCount = (uint32_t)m_numLayers;

    region.imageOffset = { 0, 0, 0 };
    region.imageExtent =
    {
        static_cast<uint32_t>(m_width),
        static_cast<uint32_t>(m_height),
        static_cast<uint32_t>(m_depth)
    };
}

void Image::CheckImageLayout(uint32_t baseMip, uint32_t numMips, uint32_t baseLayer, uint32_t numLayers, VkImageLayout oldLayout) const
{
    if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED)
        return;

    for (uint32_t m = baseMip; m < baseMip + numMips; ++m)
    {
        for (uint32_t a = baseLayer; a < baseLayer + numLayers; ++a)
        {
            const SubresourceState* state = GetSubresourceState(m, a);
            assert(state->m_imageLayout == oldLayout);
        }
    }
}

void Image::SetImageLayout(uint32_t baseMip, uint32_t numMips, uint32_t baseLayer, uint32_t numLayers, VkImageLayout newLayout)
{
    for (uint32_t m = baseMip; m < baseMip + numMips; ++m)
    {
        for (uint32_t a = baseLayer; a < baseLayer + numLayers; ++a)
        {
            SubresourceState* state = GetSubresourceState(m, a);
            state->m_imageLayout = newLayout;
        }
    }
}

void Image::TransitionImageLayout(
    VkCommandBuffer commandBuffer,
    uint32_t baseMip, uint32_t numMips,
    uint32_t baseLayer, uint32_t numLayers,
    VkFormat format, VkImageLayout oldLayout, VkImageLayout newLayout, VkImageAspectFlagBits aspectFlags)
{
    CheckImageLayout(baseMip, numMips, baseLayer, numLayers, oldLayout);

    //if (!strcmp(m_name.c_str(), "halfdepths4"))
    //    Log("plap\n");

    // image barrier
    VkImageMemoryBarrier barrier = {};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.oldLayout = oldLayout; // VK_IMAGE_LAYOUT_UNDEFINED if previous contents can be discarded
    barrier.newLayout = newLayout;

    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;	// we're keeping the same queue family
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;	// "

    barrier.image = m_vkImage;
    barrier.subresourceRange.aspectMask = aspectFlags;
    barrier.subresourceRange.baseMipLevel = baseMip;
    barrier.subresourceRange.levelCount = numMips;
    barrier.subresourceRange.baseArrayLayer = baseLayer;
    barrier.subresourceRange.layerCount = numLayers;

    VkPipelineStageFlags sourceStage;
    VkPipelineStageFlags destinationStage;

    struct Help
    {
        static void PopulateMaskAndStage(const VkImageLayout imageLayout, VkAccessFlags& accessMask, VkPipelineStageFlags& stage)
        {
            switch (imageLayout)
            {
            case VK_IMAGE_LAYOUT_UNDEFINED:
                accessMask = 0;
                stage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
                break;
            case VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:
            case VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL:
                accessMask = (imageLayout == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL) ? VK_ACCESS_TRANSFER_READ_BIT : VK_ACCESS_TRANSFER_WRITE_BIT;
                stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
                break;
            case VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:
                accessMask = VK_ACCESS_SHADER_READ_BIT;
                stage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
                break;
            case VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL:
                accessMask = /*VK_ACCESS_COLOR_ATTACHMENT_READ_BIT*/VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
                stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
                break;
            case VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL:
                accessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT;
                stage = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
                break;
            case VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL:
                accessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
                stage = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
                break;
            case VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_STENCIL_ATTACHMENT_OPTIMAL:
                accessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
                stage = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
                break;
            case VK_IMAGE_LAYOUT_PRESENT_SRC_KHR:
                accessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
                stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
                break;
            case VK_IMAGE_LAYOUT_GENERAL:
                accessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
                stage = VK_PIPELINE_STAGE_ALL_GRAPHICS_BIT;
                break;
            default:
                assertm(false, "imageLayout case not handled yet");
            }
        }
    };

    Help::PopulateMaskAndStage(oldLayout, barrier.srcAccessMask, sourceStage);
    Help::PopulateMaskAndStage(newLayout, barrier.dstAccessMask, destinationStage);

    vkCmdPipelineBarrier(
        commandBuffer,
        sourceStage, destinationStage,	// pipeline stage of operations before the barrier and pipeline stage in which operations will wait on the barrier
        0,								// VK_DEPENDENCY_BY_REGION_BIT turns barrier into a per-region condtion
        0, nullptr,						// memory barriers
        0, nullptr,						// buffer memory barriers
        1, &barrier						// image memory barriers
    );

    SetImageLayout(baseMip, numMips, baseLayer, numLayers, newLayout);
}

void Image::GenerateMipMaps(Queue* queue, CommandBuffer* commandBuffer, const ImageArrayLoader& arrayLoader)
{
    CommandBufferBlock cmdBlock(commandBuffer, queue);
    VkCommandBuffer vkCommandBuffer = commandBuffer->Get();

    VkImageMemoryBarrier barrier = {};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.image = m_vkImage;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    barrier.subresourceRange.baseArrayLayer = 0;
    barrier.subresourceRange.layerCount = m_numLayers;
    barrier.subresourceRange.levelCount = 1;

#ifdef TRANSITION_LAYERS_INDIVIDUALLY
    for (uint32_t layer = 0; layer < m_numLayers; ++layer)
    {
        barrier.subresourceRange.baseArrayLayer = layer;
        barrier.subresourceRange.layerCount = 1;
#endif

        // start from first sub-mip
        for (uint32_t i = 1; i < m_mipLevels; i++)
        {
            const ImageLoader::LoadResult::MipData& mipData = arrayLoader.imageResult.mipData[i - 1];
            int32_t mipWidth = mipData.width;
            int32_t mipHeight = mipData.height;

            // wait for previous mip level to be filled (by initial vkCmdCopyBufferToImage(), or by previous blit command)
            // and transition it from TRANSFER_DST to TRANSFER_SRC
            barrier.subresourceRange.baseMipLevel = i - 1;
            barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
            barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;

            vkCmdPipelineBarrier(vkCommandBuffer,
                VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0,
                0, nullptr,
                0, nullptr,
                1, &barrier);

            // prepare blit from previous level to current level
            VkImageBlit blit = {};

            blit.srcOffsets[0] = { 0, 0, 0 };
            blit.srcOffsets[1] = { mipWidth, mipHeight, 1 };
            blit.srcSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            blit.srcSubresource.mipLevel = i - 1;
            #ifdef TRANSITION_LAYERS_INDIVIDUALLY
            blit.srcSubresource.baseArrayLayer = layer;
            blit.srcSubresource.layerCount = 1;
            #else
            blit.srcSubresource.baseArrayLayer = 0;
            blit.srcSubresource.layerCount = m_numLayers;
            #endif

            blit.dstOffsets[0] = { 0, 0, 0 };
            blit.dstOffsets[1] = { mipWidth > 1 ? mipWidth / 2 : 1, mipHeight > 1 ? mipHeight / 2 : 1, 1 };
            blit.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            blit.dstSubresource.mipLevel = i;
            #ifdef TRANSITION_LAYERS_INDIVIDUALLY
            blit.dstSubresource.baseArrayLayer = layer;
            blit.dstSubresource.layerCount = 1;
            #else
            blit.dstSubresource.baseArrayLayer = 0;
            blit.dstSubresource.layerCount = m_numLayers;
            #endif

            vkCmdBlitImage(vkCommandBuffer,
                m_vkImage, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                m_vkImage, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                1, &blit,
                VK_FILTER_LINEAR);

            // transition previous mip level from TRANSFER_SRC to SAHDER_READ_ONLY (now we're done with it)
            barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
            barrier.newLayout = DefaultReadLayout;
            barrier.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
            barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

            vkCmdPipelineBarrier(vkCommandBuffer,
                VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0,
                0, nullptr,
                0, nullptr,
                1, &barrier);
        }

        // transition the final mip level to SHADER_READ_ONLY
        barrier.subresourceRange.baseMipLevel = m_mipLevels - 1;
        barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier.newLayout = DefaultReadLayout;
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

        vkCmdPipelineBarrier(vkCommandBuffer,
            VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0,
            0, nullptr,
            0, nullptr,
            1, &barrier);
#ifdef TRANSITION_LAYERS_INDIVIDUALLY
    }
#endif

    // clearly image layout is a bit more nuanced inside this function (ie. varies per mip), but at the end we're fixed
    SetImageLayout(0, m_mipLevels, 0, m_numLayers, DefaultReadLayout);
}
