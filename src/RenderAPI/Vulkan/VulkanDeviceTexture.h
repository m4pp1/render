#pragma once
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/Texture/TextureSetup.h"
#include "RenderAPI/Base/Texture/TextureSampler.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/Image.h"
#include "RenderAPI/Vulkan/Abstractions/ImageSampler.h"
#include "RenderAPI/Vulkan/Abstractions/Buffer.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/DeviceTypes.h"

class VulkanTexture : public Texture
{
public:
	VulkanTexture(const Image& image, const std::string& name, UINT width, UINT height, Type type, int layerCount, VkImageAspectFlags aspectMask, bool isExclusivelyStagingTexture)
		: Texture(name, width, height, type)
		, m_image(image)
        , m_isExclusivelyStagingTexture(isExclusivelyStagingTexture)
	{
        VkImageViewType vkImageType;
        switch (type)
        {
        case Texture::Texture2D:
        case Texture::DepthBuffer:
        case Texture::RenderTarget:
            if (layerCount > 1)
                vkImageType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
            else
                vkImageType = VK_IMAGE_VIEW_TYPE_2D;
            break;
        case Texture::CubeMap:
            vkImageType = VK_IMAGE_VIEW_TYPE_CUBE;
            break;
        default:
            assert(false);
        }

        if (isExclusivelyStagingTexture)
            m_imageView.vkImageView = nullptr;
        else
            m_imageView.Init(gVulkan.GetVkDevice(), m_image.vkImage, vkImageType, image.m_format, aspectMask, layerCount);
	}
	~VulkanTexture()
	{
		// TODO: consistency fail LogicalDevice vs vkLogicalDevice
		if (m_imageView.vkImageView)
            m_imageView.Done(gVulkan.GetVkDevice());

        if (m_image.vkImage)
            m_image.Done(&gVulkan.m_logicalDevice);
	}

    // - if this is being done frequently, you may want to cache the staging buffer
    // - slightly suprised this works on non-staging buffers, either the image to buffer handles converting it to VK_IMAGE_TILING_LINEAR 
    //   or VK_IMAGE_TILING_OPTIMAL doesn't differ for me
    // - this strategy sounds better if you're doing itrepeatedly
    //   https://stackoverflow.com/questions/40574668/how-to-update-texture-for-every-frame-in-vulkan
    void* MapRead(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, Queue* queue, UINT* rowPitch, UINT* depthPitch)
    {
        void* returnBuffer = nullptr;

        // transition the image for reading
        {
            CommandBufferBlock cmdBlock(commandBuffer, queue);

            VkImageLayout srcLayout;
            if (m_isExclusivelyStagingTexture)
                srcLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            else
                srcLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

            m_image.TransitionImageLayout(
                cmdBlock.Get(),
                m_image.m_layers,
                m_image.m_format,
                srcLayout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                VK_IMAGE_ASPECT_COLOR_BIT);
        }

        // copy the image to our staging buffer
        {
            CommandBufferBlock cmdBlock(commandBuffer, queue);

            // TODO: handle formats properly
            *rowPitch = m_image.m_width * (UINT)gVulkan.GetBytesPerPixel(m_image.m_format);
            *depthPitch = *rowPitch * m_image.m_height;

            m_staging.InitBase(logicalDevice, m_image.m_size, VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

            VkBufferImageCopy bufferImageCopy;
            m_image.PopulateBufferImageCopy(bufferImageCopy);

            vkCmdCopyImageToBuffer(
                cmdBlock.Get(),
                m_image.vkImage,
                VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                m_staging.vkBuffer,
                1,
                &bufferImageCopy);

            returnBuffer = m_staging.Map(logicalDevice->GetDevice(), 0, m_image.m_size);
        }

        // transition back to shader_read
        if (m_isExclusivelyStagingTexture == false)
        {
            CommandBufferBlock cmdBlock(commandBuffer, queue);

            m_image.TransitionImageLayout(
                cmdBlock.Get(),
                m_image.m_layers,
                m_image.m_format,
                VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                VK_IMAGE_ASPECT_COLOR_BIT);
        }

        return returnBuffer;
    }

    void Unmap(LogicalDevice* logicalDevice)
    {
        m_staging.Unmap(logicalDevice->GetDevice());
        m_staging.Done(logicalDevice);
    }

    static void Copy(VulkanTexture* deviceSrcTexture, VulkanTexture* deviceDstTexture)
    {
        VkImageCopy imageCopy = { 0 };
        imageCopy.srcSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        imageCopy.srcSubresource.layerCount = deviceSrcTexture->m_image.m_layers;
        imageCopy.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        imageCopy.dstSubresource.layerCount = deviceDstTexture->m_image.m_layers;
        imageCopy.extent.width = deviceSrcTexture->m_image.m_width;
        imageCopy.extent.height = deviceSrcTexture->m_image.m_height;
        imageCopy.extent.depth = 1; // TODO: 3d images

        {
            CommandBufferBlock cmdBlock(gVulkan.m_tempCommandBuffer, gVulkan.m_logicalDevice.GetQueue());

            // transition dstTexture to DST_OPTIMAL (for writing)
            deviceDstTexture->m_image.TransitionImageLayout(
                cmdBlock.Get(),
                deviceDstTexture->m_image.m_layers,
                deviceDstTexture->m_image.m_format,
                VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                VK_IMAGE_ASPECT_COLOR_BIT);

            // transition srcTexture to SRC_OPTIMAL (for reading)
            deviceSrcTexture->m_image.TransitionImageLayout(
                cmdBlock.Get(),
                deviceSrcTexture->m_image.m_layers,
                deviceSrcTexture->m_image.m_format,
                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                VK_IMAGE_ASPECT_COLOR_BIT);
        }

        {
            CommandBufferBlock cmdBlock(gVulkan.m_tempCommandBuffer, gVulkan.m_logicalDevice.GetQueue());

            // copy from dest to source
            vkCmdCopyImage(
                cmdBlock.Get(),
                deviceSrcTexture->m_image.vkImage,
                VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                deviceDstTexture->m_image.vkImage,
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                1, &imageCopy);

            // finally transition source back to SHADER_READ_ONLY_OPTIMAL
            deviceSrcTexture->m_image.TransitionImageLayout(
                cmdBlock.Get(),
                1,
                deviceSrcTexture->m_image.m_format,
                VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                VK_IMAGE_ASPECT_COLOR_BIT);
        }
    }

    void InternalResize(int newWidth, int newHeight)
    {
        m_width = newWidth;
        m_height = newHeight;
    }

    void InternalClear(LogicalDevice* logicalDevice, bool free)
    {
        if (free)
        {
            m_image.Done(logicalDevice);
            m_imageView.Done(logicalDevice->GetDevice());
        }

        m_image.vkImage = nullptr;
        m_imageView.vkImageView = nullptr;
    }

    VkImage GetVkImage() { return m_image.vkImage; }
    VkImageView GetVkImageView() { return m_imageView.vkImageView; }

	Image m_image;
	ImageView m_imageView;
    bool m_isExclusivelyStagingTexture;
    Buffer m_staging;
    DeviceRenderTargetFormat m_renderTargetFormat; // if applicable
};

class VulkanTextureSampler : public TextureSampler
{
public:
	VulkanTextureSampler(const TextureSamplerSetup& samplerSetup)
	{
		m_imageSampler.Init(gVulkan.GetVkDevice(), samplerSetup);
	}
	~VulkanTextureSampler()
	{
		m_imageSampler.Done(gVulkan.GetVkDevice());
	}

	ImageSampler m_imageSampler;
};
