#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanPass.h"
#include "RenderAPI/Device.h"

Pass* Device::CreatePass(const ResourceName& debugName, const PassSetup& renderPassSetup)
{
    return new VulkanPass(renderPassSetup, gVulkan.m_swapChain);
}

void Device::BeginPass(Pass* renderPass)
{
    VulkanPass* deviceRenderPass = (VulkanPass*)renderPass;

    deviceRenderPass->Begin(gVulkan.m_acquiredImageIndex, gVulkan.m_swapChain.GetExtent(), gVulkan.m_currCommandBuffer);
    gVulkan.m_currRenderPass = deviceRenderPass;
}

void Device::EndPass(Pass* renderPass)
{
    VulkanPass* deviceRenderPass = (VulkanPass*)renderPass;

    deviceRenderPass->End(gVulkan.m_currCommandBuffer);
    gVulkan.m_currRenderPass = nullptr;
}
