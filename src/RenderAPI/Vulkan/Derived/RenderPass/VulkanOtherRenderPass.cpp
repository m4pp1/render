#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/RenderPass/VulkanOtherRenderPass.h"
#include "RenderAPI/Vulkan/Derived/VulkanTexture.h"

VulkanOtherRenderPass::VulkanOtherRenderPass(
    const std::vector<SwapIndexTextureSet>& swapIndexTextures, Texture* depthStencilTexture, 
    SwapChain& swapChain, const ResourceName& debugName, const RenderPassSetup& renderPassSetup)
    : VulkanRenderPass(swapIndexTextures, depthStencilTexture, swapChain, debugName, renderPassSetup)
{
}

VulkanOtherRenderPass::~VulkanOtherRenderPass()
{
    if (m_attached)
        Detach(&gVulkan.m_logicalDevice);
}

void VulkanOtherRenderPass::VirtualAttach(LogicalDevice* logicalDevice, const SwapChain& swapChain)
{
    for (int swapIndex = 0; swapIndex < swapChain.GetNum(); ++swapIndex)
    {
        SwapIndexTextureSet& swapIndexTextures = m_swapIndexTextureSets[swapIndex];
        SwapIndexData& swapIndexData = m_swapIndexData[swapIndex];

        swapIndexData.m_targetData.resize(swapIndexTextures.m_targetTextures.size());

        for (int targetIndex = 0; targetIndex < swapIndexTextures.m_targetTextures.size(); ++targetIndex)
        {
            VulkanTexture* targetTexture = (VulkanTexture*)(swapIndexTextures.m_targetTextures[targetIndex]);
            TargetData& targetData = swapIndexData.m_targetData[targetIndex];

            EnsureTextureAttached(targetTexture, swapChain);

            targetData.m_vkImage = targetTexture->m_image.vkImage;
            targetData.m_imageView = targetTexture->m_imageView;
        }
    }
}

// this is fiddly, we need to keep the Texture pointers, but remove their guts :O
void VulkanOtherRenderPass::VirtualDetach(LogicalDevice* logicalDevice)
{
    for (SwapIndexTextureSet& swapIndexTextures : m_swapIndexTextureSets)
    {
        for (Texture* targetTexture : swapIndexTextures.m_targetTextures)
        {
            // destroy the internal resources
            // but keep the Texture, as things are referring to it
            VulkanTexture* deviceTargetTexture = (VulkanTexture*)targetTexture;
            deviceTargetTexture->InternalClear(&gVulkan.m_logicalDevice, true);
        }
    }
}
