#include "stdafx.h"
#include "RenderAPI/Vulkan/VulkanDeviceRenderPass.h"

VkRenderPass                    VulkanRenderPass::s_vkBakedRenderPass[num_BakedRenderPass];
std::vector<VulkanRenderPass*>  VulkanRenderPass::s_allRenderPass;
bool                            VulkanRenderPass::s_attached = false;

RenderPass* Device::CreateRenderPass(const ResourceName& debugName, enum BakedRenderPass bakedRenderPass, const RenderTargetFormat renderTargetFormat, RenderPass* inputPass)
{
    return VulkanRenderPass::CreateRenderPass(debugName, bakedRenderPass, renderTargetFormat, inputPass);
}

void Device::BeginPass(RenderPass* renderPass)
{
    VulkanRenderPass* deviceRenderPass = (VulkanRenderPass*)renderPass;
    if (deviceRenderPass == nullptr)
        deviceRenderPass = gVulkan.GetDefaultRenderPass();

    deviceRenderPass->Begin(gVulkan.m_acquiredImageIndex, gVulkan.m_swapChain.GetExtent(), gVulkan.m_currCommandBuffer);
}

void Device::EndPass(RenderPass* renderPass)
{
    VulkanRenderPass* deviceRenderPass = (VulkanRenderPass*)renderPass;
    if (deviceRenderPass == nullptr)
        deviceRenderPass = gVulkan.GetDefaultRenderPass();

    deviceRenderPass->End(gVulkan.m_currCommandBuffer);
}
