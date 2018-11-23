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
    static VulkanRenderPass* CreateRenderPass(const ResourceName& debugName, const RenderPassSetup& renderPassSetup, VkExtent2D* overrideExtent);

    VulkanRenderPass(
        const std::vector<SwapIndexTextureSet>& swapIndexTextures, Texture* depthStencilTexture,
        const SwapChain& swapChain,
        const ResourceName& debugName,
        const RenderPassSetup& renderPassSetup);

    ~VulkanRenderPass();

    void Attach(LogicalDevice* logicalDevice, const SwapChain& swapChain, const VkExtent2D& extent, const bool isFinal, RenderPass* inputPass, RenderPass* refOutputPass);
    void Detach(LogicalDevice* logicalDevice);
    static void StaticDestroyVkRenderPasses();

    void Begin(uint32_t swapIndex, const VkExtent2D& extent, CommandBuffer* commandBuffer);
    void End(CommandBuffer* commandBuffer);
    
    static VkRenderPass StaticGetVkRenderPass() { assert(s_vkRenderPass); return s_vkRenderPass; }

private:
    void AttachTextures(LogicalDevice* logicalDevice, const SwapChain& swapChain, const VkExtent2D& extent, const bool isFinal, RenderPass* refOutputPass);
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
    static VkRenderPass s_vkRenderPass;

    // persistent data
    RenderPassSetup             m_renderPassSetup;
    std::string                 m_name;
    bool                        m_attached;
    VkFormat                    m_vkFormat;

    // transient data
    std::vector<VkFramebuffer>  m_vkFrameBuffers;
    VkExtent2D                  m_attachedExtent;
    VulkanTexture*			    m_depthStencil;
    VkRenderPass                m_vkRenderPass;
    bool                        m_targetsSwapChain;
};