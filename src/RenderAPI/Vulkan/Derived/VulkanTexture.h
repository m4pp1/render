#pragma once
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/Texture/TextureSetup.h"
#include "RenderAPI/Base/Texture/TextureLayout.h"
#include "RenderAPI/Base/Texture/TextureViewMap.h"
#include "RenderAPI/Vulkan/Abstractions/Image.h"
#include "RenderAPI/Vulkan/Abstractions/ImageView.h"
#include "RenderAPI/Vulkan/Abstractions/Buffer.h"
#include "RenderAPI/Vulkan/Derived/VulkanRenderPass.h" // for USE_BUFFER_PER_SWAP_INDEX
#include "RenderAPI/Vulkan/Vulkan.h" // not ideal, but we need gVulkan.m_acquiredImageIndex
#include "RenderAPI/DeviceTypes.h"

class LogicalDevice;
class SwapChain;

class VulkanTexture : public Texture
{
public:
    static VulkanTexture* CreateFromFile(const TextureSetup& setup);
    static VulkanTexture* CreateBackBufferRenderTarget(const std::string& name, const SwapChain& swapChain);
    static VulkanTexture* CreateRenderTarget(const std::string& name, const unsigned int width, const unsigned int height, const unsigned int depth, const unsigned int numMips, const unsigned int numLayers, DeviceRenderTargetFormat format, const bool isDynamic);
    static VulkanTexture* CreateDepthBuffer(const std::string& name, const unsigned int width, const unsigned int height, const unsigned int numMips, const unsigned int numLayers);
    static VulkanTexture* CreateStagingTexture(const std::string& name, const unsigned int width, const unsigned int height, const unsigned int depth, const unsigned int numMips, const unsigned int numLayers, Texture::Type textureType, DeviceRenderTargetFormat format, const VkFormat stagingFormat);

    enum MapType { MapType_None, MapType_Read, MapType_Write };
    void* Map(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, Queue* queue, const MapType mapType, uint* rowPitch, uint* depthPitch);
    void Unmap(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, Queue* queue);

    static void Copy(VulkanTexture* deviceSrcTexture, VulkanTexture* deviceDstTexture, const bool immediate);
#if 0
    static void CopyCurrentSwapIndexToStaging(VulkanTexture* deviceSrcTexture, VulkanTexture* deviceDstTexture, bool immediate);
    static void CopyImage(Image& srcImage, Image& dstImage, const bool immediate); // TODO: we seriously need some 'private' in here
#endif

    void InternalClear(LogicalDevice* logicalDevice, bool free);

    size_t GetNumImages() { return m_images.size(); }

    void AddStagingBuffer(const Buffer& buffer) { m_stagingBuffers.push_back(buffer); }
    Buffer& GetStagingBuffer(const size_t swapIndex) { return m_stagingBuffers[swapIndex]; } // could be internal
    size_t GetNumStagingBuffers() const { return m_stagingBuffers.size(); }
    const VkFormat GetStagingFormat() const { return m_stagingFormat; }

    const size_t TranslateSwapIndex(const size_t index) const
    {
#ifdef USE_BUFFER_PER_SWAP_INDEX
        return (GetType() == VulkanTexture::DepthBuffer) ? 0 : index;
#else
        if (GetFlags() & (Flag_Present | Flag_Dynamic))
            return index;

        //assert(m_SRVs.size() == 1); << removing for now as we'd have to do a lookup to check this TODO: fixme somehow
        return 0;
#endif
    }

    const size_t GetCurrentSwapIndex() const
    {
        return TranslateSwapIndex(gVulkan.m_acquiredImageIndex);
    }

    const size_t GetNumImages() const { return m_images.size(); }

    const Image& GetImage(const size_t index) const { return m_images[index]; }
    const Image& GetCurrentSwapImage() const { return m_images[GetCurrentSwapIndex()]; }

    VkImage GetVkImage(const size_t index) { return m_images[index].m_vkImage; }
    
    // methods for TextureViewMap<>
    typedef std::vector<ImageView> TImageViewArray; // TODO: likely this can become a flat array[4], reducing changes for now as some things check size()
    struct Base
    { 
        Base()
        {
            m_array.reserve(MaxImages);
        }
        
        TImageViewArray m_array;
    };
    struct SRV : public Base {};
    struct RTV : public Base {};

    void CreateTextureViewResource(const TextureViewData& viewData, SRV* srv);
    void CreateTextureViewResource(const TextureViewData& viewData, RTV* rtv);
    void DestroyTextureViewResource(SRV& srv);
    void DestroyTextureViewResource(RTV& rtv);

    // this needs extending to support more views, likely more explicit, eg. SRV, DSV, RTV and probably an 'all' for use in FrameBuffer's to ensure we transition fully
    // note: these all fetch on demand
    VkImageView GetSRV(const TextureViewData& viewData, const size_t swapIndex) { const SRV& srv = m_SRVs.Get(viewData); return srv.m_array[swapIndex].m_vkImageView; }
    VkImageView GetRTV(const TextureViewData& viewData, const size_t swapIndex) { const RTV& rtv = m_RTVs.Get(viewData); return rtv.m_array[swapIndex].m_vkImageView; }

    const VkFormat GetVkFormat() const { return m_images[0].m_format; }

    const DeviceRenderTargetFormat GetDeviceRenderTargetFormat() const { return m_renderTargetFormat; }

    void CopyImagesFrom(VulkanTexture* other);

    static VkImageLayout StaticTextureLayoutToVkLayout(TextureLayout textureLayout, bool isDepthStencil, bool forceUndefined = false);

private:
    VulkanTexture(
        const std::string& name, uint width, uint height, uint depth, uint numMips, uint numLayers, Type type, uint flags,
        VkImageAspectFlags fullAspectMask, const std::vector<Image>& images, DeviceRenderTargetFormat renderTargetFormat, bool isMono, bool targetsSwapChain);
    ~VulkanTexture();

    static void CopyInternal(VulkanTexture* deviceSrcTexture, VulkanTexture* deviceDstTexture, VkCommandBuffer vkCmdBuffer);

    static bool IsMono(DeviceRenderTargetFormat format);
    static bool NeedsSwizzle(DeviceRenderTargetFormat format) { return IsMono(format); }

    void InitImageView(
        const Image& image, const VkComponentMapping vkComponentMapping, VkImageAspectFlags vkAspectFlags,
        const TextureViewData& viewData, ImageView& imageView) const;

    const static size_t MaxImages = 4;
    std::vector<Image> m_images;

    VkImageAspectFlags m_fullAspectMask;
    bool m_isMono;

    // separate read and write views. we want to read mono textures as R000, per dx
    // but when a VkFrameBuffer writes to them, they can't have a swizzle.
    // potentially we could store the wImageView in the VulkanRenderPass, created on demand,
    // but there are likely other situations where we want to write to a texture.
    TextureViewMap<VulkanTexture, SRV, const SRV&> m_SRVs;
    TextureViewMap<VulkanTexture, RTV, const RTV&> m_RTVs;

    // staging
    bool m_isExclusivelyStagingTexture;
    std::vector<Buffer> m_stagingBuffers;
    VkFormat m_stagingFormat;
    MapType m_mapType;

    DeviceRenderTargetFormat m_renderTargetFormat; // if applicable
    bool m_targetsSwapChain;
};