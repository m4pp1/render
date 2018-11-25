#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanRenderPass.h"
#include "RenderAPI/Device.h"

RenderPass* Device::s_mainPass = nullptr; // TODO: remove me?

RenderPass* Device::CreateRenderPass(const ResourceName& debugName, const RenderPassSetup& renderPassSetup)
{
    return new VulkanRenderPass(renderPassSetup, gVulkan.m_swapChain);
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
