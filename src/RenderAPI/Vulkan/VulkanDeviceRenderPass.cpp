#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/RenderPass/VulkanRenderPass.h"
#include "RenderAPI/Device.h"

std::vector<VulkanRenderPass::SetupToPass>  VulkanRenderPass::s_setupToPass;
std::vector<VulkanRenderPass*>              VulkanRenderPass::s_allRenderPass;
bool                                        VulkanRenderPass::s_attached;

RenderPass* Device::s_mainPass = nullptr;

RenderPass* Device::CreateRenderPass(const ResourceName& debugName, const RenderPassSetup& renderPassSetup)
{
    return VulkanRenderPass::CreateRenderPass(debugName, renderPassSetup);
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
