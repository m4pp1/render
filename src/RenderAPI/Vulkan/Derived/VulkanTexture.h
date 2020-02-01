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
    VulkanTexture(const std::string& name, UINT width, UINT height, UINT depth, UINT numMips, UINT numLayers, Type type, UINT flags);

    static bool IsMono(DeviceRenderTargetFormat format);
    static bool NeedsSwizzle(DeviceRenderTargetFormat format) { return IsMono(format); }

    void Create(int layerCount, VkImageAspectFlags aspectMask, bool isMono, bool isExclusivelyStagingTexture);
    void CreateBackBufferRenderTarget(const SwapChain& swapChain);
    void CreateRenderTarget(const unsigned int width, const unsigned int height, const unsigned int depth, const unsigned int numMips, const unsigned int numLayers, DeviceRenderTargetFormat format);
    void CreateDepthBuffer(const unsigned int width, const unsigned int height);

    enum MapType { MapType_None, MapType_Read, MapType_Write };
    void* Map(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, Queue* queue, const MapType mapType, UINT* rowPitch, UINT* depthPitch);
    void Unmap(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, Queue* queue);

    static void Copy(VulkanTexture* deviceSrcTexture, VulkanTexture* deviceDstTexture, const bool immediate);
#if 0
    static void CopyCurrentSwapIndexToStaging(VulkanTexture* deviceSrcTexture, VulkanTexture* deviceDstTexture, bool immediate);
    static void CopyImage(Image& srcImage, Image& dstImage, const bool immediate); // TODO: we seriously need some 'private' in here
#endif

    void UpdateName();

    void InternalClear(LogicalDevice* logicalDevice, bool free);

    void AddImage(const Image& image) { m_images.push_back(image); }
    size_t GetNumImages() { return m_images.size(); }

    void AddStagingBuffer(const Buffer& buffer) { m_stagingBuffers.push_back(buffer); }
    Buffer& GetStagingBuffer(const size_t swapIndex) { return m_stagingBuffers[swapIndex]; } // could be internal
    size_t GetNumStagingBuffers() const { return m_stagingBuffers.size(); }
    void SetStagingFormat(const VkFormat format) { m_stagingFormat = format; }
    const VkFormat GetStagingFormat() const { return m_stagingFormat; }

    const size_t TranslateSwapIndex(const size_t index) const
    {
#ifdef USE_BUFFER_PER_SWAP_INDEX
        return (GetType() == VulkanTexture::DepthBuffer) ? 0 : index;
#else
        if (GetFlags() & Flag_Present)
            return index;

        //assert(m_rImageViews.size() == 1); << removing for now as we'd have to do a lookup to check this TODO: fixme somehow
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
    
    //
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
    //struct StencilSRV : public Base {};

    void CreateTextureViewResource(const TextureViewData& viewData, SRV* srv);
    //void CreateTextureViewResource(const TextureViewData& viewData, StencilSRV* srv);
    void CreateTextureViewResource(const TextureViewData& viewData, RTV* rtv);
    void DestroyTextureViewResource(SRV& srv);
    //void DestroyTextureViewResource(StencilSRV& srv);
    void DestroyTextureViewResource(RTV& rtv);

    // this needs extending to support more views, likely more explicit, eg. SRV, DSV, RTV and probably an 'all' for use in FrameBuffer's to ensure we transition fully
    // TODO: rename me & the members
    // note: these all fetch on demand
    VkImageView GetRVkImageView       (const TextureViewData& viewData, const size_t swapIndex) { return m_rImageViews.Get(viewData).m_array[swapIndex].m_vkImageView; }
    VkImageView GetWVkImageView       (const TextureViewData& viewData, const size_t swapIndex) { return m_wImageViews.Get(viewData).m_array[swapIndex].m_vkImageView; }
    //VkImageView GetRStencilVkImageView(const TextureViewData& viewData, const size_t swapIndex) { return m_rStencilImageViews.Get(viewData).m_array[swapIndex].m_vkImageView; }

    const VkFormat GetVkFormat() const { return m_images[0].m_format; }

    const DeviceRenderTargetFormat GetDeviceRenderTargetFormat() const { return m_renderTargetFormat; }

    void CopyImagesFrom(VulkanTexture* other);

    static VkImageLayout StaticTextureLayoutToVkLayout(TextureLayout textureLayout, bool isDepthStencil, bool forceUndefined = false);

private:
    ~VulkanTexture();

    static void CopyInternal(VulkanTexture* deviceSrcTexture, VulkanTexture* deviceDstTexture, VkCommandBuffer vkCmdBuffer);

    void InitImageView(
        const Image& image, const VkComponentMapping vkComponentMapping, VkImageAspectFlags vkAspectFlags,
        const TextureViewData& viewData, ImageView& imageView) const;

    VkImageAspectFlags m_fullAspectMask;
    bool m_isMono;

    const static size_t MaxImages = 4;
    std::vector<Image> m_images;

    // separate read and write views. we want to read mono textures as R000, per dx
    // but when a VkFrameBuffer writes to them, they can't have a swizzle.
    // potentially we could store the wImageView in the VulkanRenderPass, created on demand,
    // but there are likely other situations where we want to write to a texture.
    TextureViewMap<VulkanTexture, SRV> m_rImageViews;
    TextureViewMap<VulkanTexture, RTV> m_wImageViews;
    //TextureViewMap<VulkanTexture, StencilSRV> m_rStencilImageViews;

    // staging
    bool m_isExclusivelyStagingTexture;
    std::vector<Buffer> m_stagingBuffers;
    VkFormat m_stagingFormat;
    MapType m_mapType;

    DeviceRenderTargetFormat m_renderTargetFormat; // if applicable
    bool m_targetsSwapChain;
};