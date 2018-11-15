#pragma once
#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/RenderPass/VulkanRenderPass.h"

// final pass: pulls VkImage[]s from SwapChain
class VulkanFinalRenderPass : public VulkanRenderPass
{
public:
    VulkanFinalRenderPass(
        const std::vector<SwapIndexTextureSet>& swapIndexTextures, Texture* depthStencilTexture, 
        const SwapChain& swapChain, const ResourceName& debugName, const RenderPassSetup& renderPassSetup);
    ~VulkanFinalRenderPass();

protected:
    void VirtualAttach(LogicalDevice* logicalDevice, const SwapChain& swapChain);
    void VirtualDetach(LogicalDevice* logicalDevice);
};