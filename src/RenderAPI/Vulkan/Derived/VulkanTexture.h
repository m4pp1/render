#pragma once
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/Texture/TextureSetup.h"
#include "RenderAPI/Vulkan/Abstractions/Image.h"
#include "RenderAPI/Vulkan/Abstractions/ImageView.h"
#include "RenderAPI/Vulkan/Abstractions/Buffer.h"
#include "RenderAPI/DeviceTypes.h"

class LogicalDevice;
class SwapChain;

class VulkanTexture : public Texture
{
public:
    VulkanTexture(const std::string& name, UINT width, UINT height, UINT mipLevels, Type type);
    ~VulkanTexture();

    void Create(int layerCount, VkImageAspectFlags aspectMask, bool isExclusivelyStagingTexture);
    void CreateBackBufferRenderTarget(const SwapChain& swapChain);
    void CreateRenderTarget(const unsigned int width, const unsigned int height, DeviceRenderTargetFormat format);
    void CreateDepthBuffer(const unsigned int width, const unsigned int height);

    void* MapRead(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, Queue* queue, UINT* rowPitch, UINT* depthPitch);
    void Unmap(LogicalDevice* logicalDevice);

    static void Copy(VulkanTexture* deviceSrcTexture, VulkanTexture* deviceDstTexture);

    void UpdateName();

    void InternalResize(int newWidth, int newHeight)
    {
        m_width = newWidth;
        m_height = newHeight;
    }

    void InternalClear(LogicalDevice* logicalDevice, bool free);

    VkImage GetVkImage(const size_t index) { return m_images[index].m_vkImage; }
    VkImageView GetVkImageView(const size_t index) { return m_imageViews[index].m_vkImageView; }

    const static size_t MaxImages = 4;
    std::vector<Image> m_images;
    std::vector<ImageView> m_imageViews;

    bool m_isExclusivelyStagingTexture;
    Buffer m_staging;
    DeviceRenderTargetFormat m_renderTargetFormat; // if applicable
    bool m_targetsSwapChain;
};