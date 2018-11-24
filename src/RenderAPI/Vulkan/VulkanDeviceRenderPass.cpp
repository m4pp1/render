#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanRenderPass.h"
#include "RenderAPI/Device.h"

RenderPass* Device::s_mainPass = nullptr;

/* nuking for now, may never return (Potato has superceded this)
RenderPass* Device::CreateRenderPass(const ResourceName& debugName, const RenderPassSetup& renderPassSetup)
{
    return VulkanRenderPass::CreateRenderPass(debugName, renderPassSetup, nullptr);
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
*/