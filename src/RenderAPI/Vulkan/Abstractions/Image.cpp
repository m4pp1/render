#include "stdafx.h"
#include "Image.h"
#include "Buffer.h"
#include "LogicalDevice.h"
#include "CommandBuffer.h"
#include "DeferredDestroy.h"
#include "RenderAPI/Core/ImageLoader/ImageLoader.h"
#include "RenderAPI/DeviceOptions.h" // TODO: strictly this is an abstraction fail, Abstraction/ is supposed to be self-contained

// TODO: don't understand why this is necessary, but without it renderdoc reports not all the mips have been transitioned for all layers
// for now, i'm happy the error has gone :P
#define TRANSITION_LAYERS_INDIVIDUALLY

void Image::InitFromFile(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, std::vector<std::string> filenames, VkImageCreateFlags flags, bool allowRead, bool forceLinear, bool generateMips)
{
	VkDevice vkLogicalDevice = logicalDevice->GetDevice();
	Queue* queue = logicalDevice->GetQueue();
    uint32_t mipLevels = 1;

    assert(filenames.size());

    ImageLoader::LoadResult result;
    bool first = true;

    std::vector<unsigned char*> pixels;
    VkFormat vkFormat;
    for (std::vector<std::string>::const_iterator iter = filenames.begin(); iter != filenames.end(); ++iter, first = false)
    {
        const char* filename = iter->c_str();

        ImageLoader::LoadResult fileResult;
        bool ok = ImageLoader::Load(filename, 4, fileResult);
        assert(ok);

        switch (fileResult.format)
        {
        case ImageLoader::R8G8B8A8_UNORM:           vkFormat = VK_FORMAT_R8G8B8A8_UNORM;            break;
        case ImageLoader::R8G8B8A8_SNORM:           vkFormat = VK_FORMAT_R8G8B8A8_SNORM;            break;
        case ImageLoader::BC1_RGBA_UNORM_BLOCK:     vkFormat = VK_FORMAT_BC1_RGBA_UNORM_BLOCK;      break;
        case ImageLoader::BC3_UNORM_BLOCK:          vkFormat = VK_FORMAT_BC3_UNORM_BLOCK;           break;
        default: assert(false);
        }

        if (first)
        {
            result = fileResult;

            if (generateMips)
                mipLevels = static_cast<uint32_t>(std::floor(std::log2(std::max(fileResult.width, fileResult.height)))) + 1;
        }
        else
            assert(result == fileResult);

        pixels.push_back(fileResult.bytes);
    }

    if (result.numMips != 1)
    {
        mipLevels = (uint32_t)result.numMips;
        generateMips = false;
    }

    unsigned char* allPixels = pixels[0];

    if (filenames.size() > 1)
    {
        allPixels = new unsigned char[result.allMipsSize * pixels.size()];

        unsigned char* writePtr = allPixels;
        for (std::vector<unsigned char*>::const_iterator iter = pixels.begin(); iter != pixels.end(); ++iter)
        {
            unsigned char* pixels = *iter;

            memcpy(writePtr, pixels, result.allMipsSize);
            writePtr += result.allMipsSize;

            ImageLoader::Free(pixels);
        }

        result.allMipsSize *= pixels.size();
    }

	// copy to staging buffer
	Buffer staging;
	{
		staging.InitCopy(logicalDevice, allPixels, result.allMipsSize,
			VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
	}

    if (filenames.size() > 1)
        delete[] allPixels;
    else
        ImageLoader::Free(pixels[0]);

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
		result.width, 
		result.height, 
        (uint32_t)pixels.size(),
        mipLevels,
        vkFormat,
        VK_IMAGE_TILING_OPTIMAL, // we could use TextureSetup.m_forceLinear here to force VK_IMAGE_TILING_LINEAR
        flags,
        VkImageUsageFlagBits(usageFlags)); // is a target and will also be sampled)

	// transition image to optimal layout for a destination
	{
        CommandBufferBlock cmdBlock(commandBuffer, queue);

		TransitionImageLayout(commandBuffer->Get(), (uint32_t)pixels.size(), mipLevels, vkFormat, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT);
	}

	// copy the buffer to the image
	{
        CommandBufferBlock cmdBlock(commandBuffer, queue);

        VkBufferImageCopy region;
        PopulateBufferImageCopy(region);

        if (m_layers == 1)
        {
            vkCmdCopyBufferToImage(
                commandBuffer->Get(),
                staging.m_vkBuffer,
                m_vkImage,
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                1,
                &region);
        }
        else
        {
            region.imageSubresource.layerCount = 1;

            size_t fileOffset = 0;
            for (uint32_t a = 0; a < m_layers; ++a)
            {
                region.imageSubresource.baseArrayLayer = a;

                for (uint32_t m = 0; m < result.numMips; ++m)
                {
                    region.imageExtent.width  = result.mipData[m].width;
                    region.imageExtent.height = result.mipData[m].height;
                    region.bufferOffset       = result.mipData[m].offset + fileOffset;

                    region.imageSubresource.mipLevel = m;

                    vkCmdCopyBufferToImage(
                        commandBuffer->Get(),
                        staging.m_vkBuffer,
                        m_vkImage,
                        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                        1,
                        &region);
                }

                fileOffset += result.firstMipSize;
            }
        }
	}

    bool canGenerateMips = false; // The format features of dstImage must contain VK_FORMAT_FEATURE_BLIT_DST_BIT. 
    switch (vkFormat)
    {
    case VK_FORMAT_R8G8B8A8_UNORM:
    case VK_FORMAT_R8G8B8A8_SRGB:
        canGenerateMips = true;
        break;
    }

    if (generateMips && canGenerateMips)
    {
        GenerateMipMaps(queue, commandBuffer);
    }
    else
	{
        // transition image to optimal layout for a shader to read from
        CommandBufferBlock cmdBlock(commandBuffer, queue);
		TransitionImageLayout(commandBuffer->Get(), (uint32_t)pixels.size(), mipLevels, vkFormat, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT);
	}

	// free the staging buffer
	staging.Done(logicalDevice);
}

void Image::InitDepthBuffer(LogicalDevice* logicalDevice, uint32_t width, uint32_t height, VkImageUsageFlagBits usage)
{
	Init(logicalDevice, width, height, 1, 1, sDepthFormat, VK_IMAGE_TILING_OPTIMAL, 0, usage);
}

void Image::Init(LogicalDevice* logicalDevice, uint32_t width, uint32_t height, uint32_t arrayLayers, uint32_t mipLevels, VkFormat format, VkImageTiling tiling, VkImageCreateFlags flags, VkImageUsageFlagBits usage)
{
	VkDevice vkLogicalDevice = logicalDevice->GetDevice();

	VkImageCreateInfo imageInfo = {};
	imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
	imageInfo.imageType = VK_IMAGE_TYPE_2D;
	imageInfo.extent.width = static_cast<uint32_t>(width);
	imageInfo.extent.height = static_cast<uint32_t>(height);
	imageInfo.extent.depth = 1;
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

	// request requirements for IMAGE
	VkMemoryRequirements memRequirements;
    vkGetImageMemoryRequirements(vkLogicalDevice, m_vkImage, &memRequirements);

    // allocate to m_image.memory
    m_vkMemory = logicalDevice->Alloc(memRequirements, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

    // bind the image to the memory
    vkBindImageMemory(vkLogicalDevice, m_vkImage, m_vkMemory, 0);

    // set members
    m_width = width;
    m_height = height;
    m_layers = arrayLayers;
    m_mipLevels = mipLevels;
    m_format = format;
    m_size = memRequirements.size; // is this actually right?

    m_imageLayout = imageInfo.initialLayout;
}

void Image::Done(LogicalDevice* logicalDevice)
{
    // roughly as per Buffer.Done
    DeferredDestroy::Destroy(m_vkImage);
    DeferredDestroy::Destroy(m_vkMemory);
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
    region.imageSubresource.layerCount = (uint32_t)m_layers;

    region.imageOffset = { 0, 0, 0 };
    region.imageExtent =
    {
        static_cast<uint32_t>(m_width),
        static_cast<uint32_t>(m_height),
        1
    };
}

void Image::TransitionImageLayout(VkCommandBuffer commandBuffer, uint32_t arrayLayers, uint32_t mipLevels, VkFormat format, VkImageLayout oldLayout, VkImageLayout newLayout, VkImageAspectFlagBits aspectFlags) const
{
    assert(m_imageLayout == oldLayout);

    // image barrier
    VkImageMemoryBarrier barrier = {};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.oldLayout = oldLayout; // VK_IMAGE_LAYOUT_UNDEFINED if previous contents can be discarded
    barrier.newLayout = newLayout;

    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;	// we're keeping the same queue family
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;	// "

    barrier.image = m_vkImage;
    barrier.subresourceRange.aspectMask = aspectFlags;
    barrier.subresourceRange.baseMipLevel = 0;
    barrier.subresourceRange.levelCount = mipLevels;
    barrier.subresourceRange.baseArrayLayer = 0;
    barrier.subresourceRange.layerCount = arrayLayers;

    VkPipelineStageFlags sourceStage;
    VkPipelineStageFlags destinationStage;

    if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED && newLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL)
    {
        barrier.srcAccessMask = 0;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;

        sourceStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        destinationStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    }
    else if (oldLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL && newLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)
    {
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

        sourceStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
        destinationStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    }
    else if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED && newLayout == VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL)
    {
        barrier.srcAccessMask = 0;
        barrier.dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

        sourceStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        destinationStage = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT; // read in early, write in VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT
    }
    // guess based on previous
    else if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED && newLayout == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL)
    {
        barrier.srcAccessMask = 0;
        barrier.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT;

        sourceStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        destinationStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;//VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT; // ?
    }
    // guess
    else if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED && newLayout == VK_IMAGE_LAYOUT_PRESENT_SRC_KHR)
    {
        barrier.srcAccessMask = 0;
        barrier.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

        sourceStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        destinationStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    }
    // guesswork beyond this point. they work, but surely some should have VK_ACCESS_HOST_WRITE_BIT >_<
    // guess: based on flipping the reverse case
    else if (oldLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL && newLayout == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL)
    {
        barrier.srcAccessMask = VK_ACCESS_SHADER_READ_BIT;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;

        sourceStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
        destinationStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    }
    // guess
    else if (oldLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL && newLayout == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL)
    {
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;

        sourceStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
        destinationStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    }
    // guess based on VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL to VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
    else if (oldLayout == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL && newLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)
    {
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

        sourceStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
        destinationStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    }
    else if (oldLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL && newLayout == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL)
    {
        barrier.srcAccessMask = VK_ACCESS_SHADER_READ_BIT;
        barrier.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT;

        sourceStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
        destinationStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    }
    else
	{
		assert(false);
	}

	vkCmdPipelineBarrier(
		commandBuffer,
		sourceStage, destinationStage,	// pipeline stage of operations before the barrier and pipeline stage in which operations will wait on the barrier
		0,								// VK_DEPENDENCY_BY_REGION_BIT turns barrier into a per-region condtion
		0, nullptr,						// memory barriers
		0, nullptr,						// buffer memory barriers
		1, &barrier						// image memory barriers
	);

    m_imageLayout = newLayout;
}

void Image::GenerateMipMaps(Queue* queue, CommandBuffer* commandBuffer)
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
    barrier.subresourceRange.layerCount = m_layers;
    barrier.subresourceRange.levelCount = 1;

#ifdef TRANSITION_LAYERS_INDIVIDUALLY
    for (uint32_t layer = 0; layer < m_layers; ++layer)
    {
        barrier.subresourceRange.baseArrayLayer = layer;
        barrier.subresourceRange.layerCount = 1;
#endif

        int32_t mipWidth = m_width;
        int32_t mipHeight = m_height;

        // start from first sub-mip
        for (uint32_t i = 1; i < m_mipLevels; i++)
        {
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
            blit.srcSubresource.layerCount = m_layers;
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
            blit.dstSubresource.layerCount = m_layers;
#endif

            vkCmdBlitImage(vkCommandBuffer,
                m_vkImage, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                m_vkImage, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                1, &blit,
                VK_FILTER_LINEAR);

            // transition previous mip level from TRANSFER_SRC to SAHDER_READ_ONLY (now we're done with it)
            barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
            barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            barrier.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
            barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

            vkCmdPipelineBarrier(vkCommandBuffer,
                VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0,
                0, nullptr,
                0, nullptr,
                1, &barrier);

            // indepdendently reduce dimensions (TODO: this is stored in ImageLoader::LoadResult::mipData[]
            if (mipWidth > 1) mipWidth /= 2;
            if (mipHeight > 1) mipHeight /= 2;
        }

        // transition the final mip level to SHADER_READ_ONLY
        barrier.subresourceRange.baseMipLevel = m_mipLevels - 1;
        barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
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
    m_imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
}
