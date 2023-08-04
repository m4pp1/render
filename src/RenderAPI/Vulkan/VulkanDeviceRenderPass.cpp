#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanRenderPass.h"
#include "RenderAPI/Device.h"

Pass* Device::CreatePass(const ResourceName& debugName, const PassSetup& renderPassSetup)
{
    return new VulkanRenderPass(renderPassSetup, gVulkan.m_swapChain);
}

void Device::BeginPass(Pass* renderPass)
{
    VulkanRenderPass* deviceRenderPass = (VulkanRenderPass*)renderPass;

    deviceRenderPass->Begin(gVulkan.m_acquiredImageIndex, gVulkan.m_swapChain.GetExtent(), gVulkan.m_currCommandBuffer);
    gVulkan.m_currRenderPass = deviceRenderPass;
}

void Device::EndPass(Pass* renderPass)
{
    VulkanRenderPass* deviceRenderPass = (VulkanRenderPass*)renderPass;

    deviceRenderPass->End(gVulkan.m_currCommandBuffer);
    gVulkan.m_currRenderPass = nullptr;
}
