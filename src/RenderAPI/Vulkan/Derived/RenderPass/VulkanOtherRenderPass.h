#pragma once
#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/RenderPass/VulkanRenderPass.h"

// supplemental passes compatible with the main pass
// note: since the pipeline specifies the render pass, if you wish to use any pipelines usually used on the main render pass
// then you must use a compatible render targets (ie. your render targets must be the same format as the swap chain)
class VulkanOtherRenderPass : public VulkanRenderPass
{
public:
    VulkanOtherRenderPass(
        const std::vector<SwapIndexTextureSet>& swapIndexTextures, Texture* depthStencilTexture, 
        SwapChain& swapChain, const ResourceName& debugName, const RenderPassSetup& renderPassSetup);
    ~VulkanOtherRenderPass();

protected:
    void VirtualAttach(LogicalDevice* logicalDevice, const SwapChain& swapChain);
    void VirtualDetach(LogicalDevice* logicalDevice);
};