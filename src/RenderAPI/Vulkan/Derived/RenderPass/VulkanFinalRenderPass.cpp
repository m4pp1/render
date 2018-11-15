#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/RenderPass/VulkanFinalRenderPass.h"

VulkanFinalRenderPass::VulkanFinalRenderPass(
    const std::vector<SwapIndexTextureSet>& swapIndexTextures, Texture* depthStencilTexture, 
    const SwapChain& swapChain, const ResourceName& debugName, const RenderPassSetup& renderPassSetup)
    : VulkanRenderPass(swapIndexTextures, depthStencilTexture, swapChain, debugName, renderPassSetup)
{
    assertm(swapIndexTextures.size() == 0, "final pass should not receive target textures");
}

VulkanFinalRenderPass::~VulkanFinalRenderPass()
{
}

void VulkanFinalRenderPass::VirtualAttach(LogicalDevice* logicalDevice, const SwapChain& swapChain)
{
    const std::vector<VkImage>& swapChainImages = swapChain.GetSwapChainImages();

    for (int swapIndex = 0; swapIndex < m_swapIndexData.size(); ++swapIndex)
    {
        SwapIndexData& swapIndexData = m_swapIndexData[swapIndex];
        swapIndexData.m_targetData.resize(1);

        TargetData& targetData = m_swapIndexData[swapIndex].m_targetData[0];
        targetData.m_vkImage = swapChainImages[swapIndex];
        targetData.m_imageView.Init(logicalDevice->GetDevice(), targetData.m_vkImage, VK_IMAGE_VIEW_TYPE_2D, swapChain.GetFormat(), VK_IMAGE_ASPECT_COLOR_BIT, 1);
    }
}

void VulkanFinalRenderPass::VirtualDetach(LogicalDevice* logicalDevice)
{
    for (int swapIndex = 0; swapIndex < m_swapIndexData.size(); ++swapIndex)
    {
        assertm(m_swapIndexData[swapIndex].m_targetData.size() == 1, "final pass should only have one target");

        TargetData& targetData = m_swapIndexData[swapIndex].m_targetData[0];

        targetData.m_imageView.Done(logicalDevice->GetDevice());
    }
}
