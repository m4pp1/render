// RenderPass holds: the VkRenderPass, a DepthStencil texture, ImageView[]s

#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Pass/RenderPass.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"
#include "RenderAPI/Vulkan/Vulkan.h"

class LogicalDevice;
class SwapChain;
class VulkanTexture;

// base class
class VulkanRenderPass : public RenderPass
{
public:
    static RenderPass* CreateRenderPass(const ResourceName& debugName, const RenderPassSetup& renderPassSetup);

    VulkanRenderPass(
        const std::vector<SwapIndexTextureSet>& swapIndexTextures, Texture* depthStencilTexture,
        const SwapChain& swapChain,
        const ResourceName& debugName,
        const RenderPassSetup& renderPassSetup);

    ~VulkanRenderPass();

    static void StaticAttach(LogicalDevice* logicalDevice, const SwapChain& swapChain);
    static void StaticDetach(LogicalDevice* logicalDevice);
    static void StaticDestroyVkRenderPasses();

    void Begin(uint32_t swapIndex, const VkExtent2D& extent, CommandBuffer* commandBuffer);
    void End(CommandBuffer* commandBuffer);
    
    VkRenderPass GetVkRenderPass() const { return m_vkRenderPass; }

    bool m_targetsSwapChain;

protected:
    void EnsureTextureAttached(VulkanTexture* texture, const SwapChain& swapChain);

    void Attach(LogicalDevice* logicalDevice, const SwapChain& swapChain);
    void Detach(LogicalDevice* logicalDevice);

    //virtual void VirtualAttach(LogicalDevice* logicalDevice, const SwapChain& swapChain) = 0;
    //virtual void VirtualDetach(LogicalDevice* logicalDevice) = 0;

private:
    void AttachTextures(LogicalDevice* logicalDevice, const SwapChain& swapChain);
    void DetachTextures(LogicalDevice* logicalDevice);

    struct SetupToPass
    {
        RenderPassSetup     m_setup;
        VkRenderPass        m_vkRenderPass;
    };

    VkRenderPass FindOrCreateRenderPass(const RenderPassSetup& renderPassSetup, const SwapChain& swapChain);

protected:
    // semi-persistent static data
    static std::vector<VulkanRenderPass*> s_allRenderPass;
    static std::vector<SetupToPass> s_setupToPass;
    static bool s_attached;

    // persistent data
    std::string                 m_name;
    VulkanRenderPass*           m_inputPass;
    bool                        m_attached;

    // transient data
    struct TargetData
    {
        VkImage                 m_vkImage;
        ImageView               m_imageView;
    };

    struct SwapIndexData
    {
        std::vector<TargetData> m_targetData;       // redundant
        VkFramebuffer           m_vkFrameBuffer;    // so can't we keep these in a separate array?
    };

    VkRenderPass                m_vkRenderPass;
    std::vector<SwapIndexData>  m_swapIndexData;
    VulkanTexture*			    m_depthStencil;
    VkFormat                    m_vkFormat;
};