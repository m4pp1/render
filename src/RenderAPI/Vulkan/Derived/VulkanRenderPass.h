// has Attach scope
// purely internal now

#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Pass/RenderPass.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"
#include "RenderAPI/Vulkan/Vulkan.h"

class LogicalDevice;
class SwapChain;
class VulkanTexture;

class VulkanRenderPass : public RenderPass
{
public:
    VulkanRenderPass(
        const RenderPassSetup& renderPassSetup,
        const SwapChain& swapChain);
    ~VulkanRenderPass();

    void Begin(uint32_t swapIndex, const VkExtent2D& extent, CommandBuffer* commandBuffer);
    void End(CommandBuffer* commandBuffer);

    static void StaticDestroyVkRenderPasses();
    static VkRenderPass StaticGetVkRenderPass() { assert(s_vkRenderPass); return s_vkRenderPass; }

private:
    VkRenderPass FindOrCreateRenderPass(const RenderPassSetup& renderPassSetup, const SwapChain& swapChain);

    struct SetupToPass
    {
        RenderPassSetup             m_setup;
        VkRenderPass                m_vkRenderPass;
    };
    static std::vector<SetupToPass> s_setupToPass;
    static VkRenderPass             s_vkRenderPass;

    const RenderPassSetup           m_renderPassSetup;
    std::string                     m_name;
    std::vector<VkFramebuffer>      m_vkFramebuffers;
    VkRenderPass                    m_vkRenderPass;
    std::vector<VkClearValue>       m_clearValues;
};