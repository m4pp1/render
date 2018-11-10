#pragma once
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/Texture/TextureSetup.h"
#include "RenderAPI/Base/Texture/TextureSampler.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/Image.h"
#include "RenderAPI/Vulkan/Abstractions/ImageSampler.h"

class VulkanTexture : public Texture
{
public:
	VulkanTexture(const Image& image, const std::string& name, UINT width, UINT height, Type type, int layerCount, bool needsImageView)
		: Texture(name, width, height, type)
		, m_image(image)
	{
        VkImageViewType vkImageType;
        switch (type)
        {
        case Texture::Texture2D:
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

        if (needsImageView)
            m_imageView.Init(gVulkan.GetVkDevice(), m_image.vkImage, vkImageType, image.m_format, VK_IMAGE_ASPECT_COLOR_BIT, layerCount);
        else
            m_imageView.vkImageView = nullptr;
	}
	~VulkanTexture()
	{
		// TODO: consistency fail LogicalDevice vs vkLogicalDevice
		if (m_imageView.vkImageView)
            m_imageView.Done(gVulkan.GetVkDevice());

        m_image.Done(&gVulkan.m_logicalDevice);
	}

    // if this is being done frequently, you may want to cache the staging buffer
    void* MapRead(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, Queue* queue, UINT* rowPitch, UINT* depthPitch)
    {
        // transition the image for reading
        {
            CommandBufferBlock cmdBlock(commandBuffer, queue);

            m_image.TransitionImageLayout(
                cmdBlock.Get(),
                m_image.m_layers,
                m_image.m_format,
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                VK_IMAGE_ASPECT_COLOR_BIT);
        }

        {
            CommandBufferBlock cmdBlock(commandBuffer, queue);

            // TODO: handle formats properly
            *rowPitch = m_image.m_width * 4;
            *depthPitch = *rowPitch * m_image.m_height;

            m_staging.InitBase(logicalDevice, m_image.m_size, VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

            VkBufferImageCopy bufferImageCopy;
            m_image.PopulateBufferImageCopy(bufferImageCopy);

            vkCmdCopyImageToBuffer(
                cmdBlock.Get(),
                m_image.vkImage,
                VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                m_staging.vkBuffer,
                1,//VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                &bufferImageCopy);

            return m_staging.Map(logicalDevice->GetDevice(), 0, m_image.m_size);
        }
    }

    void Unmap(LogicalDevice* logicalDevice)
    {
        m_staging.Unmap(logicalDevice->GetDevice());
        m_staging.Done(logicalDevice);
    }

	Image m_image;
	ImageView m_imageView;
    Buffer m_staging;
};

class VulkanTextureSampler : public TextureSampler
{
public:
	VulkanTextureSampler(const TextureSamplerSetup& samplerSetup)
	{
		// TODO: use the samplerSetup!
		m_imageSampler.Init(gVulkan.GetVkDevice());
	}
	~VulkanTextureSampler()
	{
		m_imageSampler.Done(gVulkan.GetVkDevice());
	}

	ImageSampler m_imageSampler;
};
