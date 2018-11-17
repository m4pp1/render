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
    VulkanTexture(const std::string& name, UINT width, UINT height, Type type);
    ~VulkanTexture();

    void Create(const Image& image, int layerCount, VkImageAspectFlags aspectMask, bool isExclusivelyStagingTexture);
    void CreateRenderTarget(const unsigned int width, const unsigned int height, DeviceRenderTargetFormat format);
    void CreateDepthBuffer(const unsigned int width, const unsigned int height);
    void CreateImageView(const VkImageViewType imageViewType, const VkImageAspectFlags aspectMask, const int layerCount); // protected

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