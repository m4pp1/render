#include "stdafx.h"
#include "RenderAPI/Vulkan/VulkanDeviceRenderPass.h"

VkRenderPass                    VulkanRenderPass::s_vkBakedRenderPass[num_BakedRenderPass];
std::vector<VulkanRenderPass*>  VulkanRenderPass::s_allRenderPass;

RenderPass* Device::CreateRenderPass(const ResourceName& debugName, enum BakedRenderPass bakedRenderPass, const RenderTargetFormat renderTargetFormat, RenderPass* inputPass)
{
    switch (bakedRenderPass)
    {
    case BakedRenderPass_SingleDefaultAndResolve:
        return new VulkanFinalRenderPass(debugName, bakedRenderPass, (VulkanRenderPass*)inputPass);

    case BakedRenderPass_Default:
        return new VulkanOtherRenderPass(debugName, bakedRenderPass, (VulkanRenderPass*)inputPass);

    case BakedRenderPass_Resolve:
        return new VulkanFinalRenderPass(debugName, bakedRenderPass, (VulkanRenderPass*)inputPass);
    }

    assert(false);
    return nullptr;
}

void Device::BeginPass(RenderPass* renderPass)
{
    VulkanRenderPass* deviceRenderPass = (VulkanRenderPass*)renderPass;
    deviceRenderPass->Begin(gVulkan.m_acquiredImageIndex, gVulkan.m_swapChain.GetExtent(), gVulkan.m_currCommandBuffer);
}

void Device::EndPass(RenderPass* renderPass)
{
    VulkanRenderPass* deviceRenderPass = (VulkanRenderPass*)renderPass;
    deviceRenderPass->End(gVulkan.m_currCommandBuffer);
}
