#pragma once
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/Texture/TextureSetup.h"
#include "RenderAPI/Vulkan/Abstractions/Image.h"
#include "RenderAPI/Vulkan/Abstractions/ImageView.h"
#include "RenderAPI/Vulkan/Abstractions/Buffer.h"
#include "RenderAPI/DeviceTypes.h"

class LogicalDevice;

class VulkanTexture : public Texture
{
public:
    VulkanTexture(const Image& image, const std::string& name, UINT width, UINT height, Type type, int layerCount, VkImageAspectFlags aspectMask, bool isExclusivelyStagingTexture);
    ~VulkanTexture();

    void* MapRead(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, Queue* queue, UINT* rowPitch, UINT* depthPitch);
    void Unmap(LogicalDevice* logicalDevice);

    static void Copy(VulkanTexture* deviceSrcTexture, VulkanTexture* deviceDstTexture);

    void InternalResize(int newWidth, int newHeight)
    {
        m_width = newWidth;
        m_height = newHeight;
    }

    void InternalClear(LogicalDevice* logicalDevice, bool free);

    VkImage GetVkImage() { return m_image.vkImage; }
    VkImageView GetVkImageView() { return m_imageView.vkImageView; }

    Image m_image;
    ImageView m_imageView;
    bool m_isExclusivelyStagingTexture;
    Buffer m_staging;
    DeviceRenderTargetFormat m_renderTargetFormat; // if applicable
};