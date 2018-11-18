#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanPotato.h"
#include "RenderAPI/Vulkan/Derived/VulkanRenderPass.h"
#include "RenderAPI/Base/Pass/PostProcess.h"
#include "RenderAPI/Vulkan/Vulkan.h"

VulkanPotato::VulkanPotato(const ResourceName& name, const bool isMain)
    : m_isMain(isMain)
    , m_attached(false)
{
    RenderPassSetup passSetup;
    m_renderPass = VulkanRenderPass::CreateRenderPass(name, passSetup);

    gVulkan.RegisterAttachable(this);
}

VulkanPotato::~VulkanPotato()
{
    for (PostProcess* postProcess : m_postProcess)
    {
        if (m_attached)
            postProcess->Detach(gVulkan.g_device);

        delete postProcess;
    }

    gVulkan.UnregisterAttachable(this);

    delete m_renderPass;
}

void VulkanPotato::AddPostProcess(PostProcess* postProcess)
{
    assert(!m_attached);
    m_postProcess.push_back(postProcess);
}

void VulkanPotato::Begin()
{
    m_renderPass->Begin(gVulkan.m_acquiredImageIndex, gVulkan.m_swapChain.GetExtent(), gVulkan.m_currCommandBuffer);
}

void VulkanPotato::PostProcessAndEnd()
{
    // End() first, assumption being that no PostProces can work from the main render pass (which is incorrect)
    m_renderPass->End(gVulkan.m_currCommandBuffer);

    for (PostProcess* postProcess : m_postProcess)
        postProcess->Render(gVulkan.g_device, gVulkan.m_acquiredImageIndex);
}

void VulkanPotato::Attached(LogicalDevice* logicalDevice, const SwapChain& swapChain)
{
    bool hasPostProcess = (m_postProcess.size() != 0);

    m_renderPass->Attach(logicalDevice, swapChain, (m_isMain && !hasPostProcess), nullptr);

    VulkanRenderPass* prev = m_renderPass;
    for (size_t i = 0; i < m_postProcess.size(); ++i)
    {
        PostProcess* postProcess = m_postProcess[i];
        bool isFinal = m_isMain && (i == m_postProcess.size() - 1);

        postProcess->Attach(gVulkan.g_device, isFinal, prev);

        prev = (VulkanRenderPass*)postProcess->GetFirstRenderPass();
    }

    m_attached = true;
}

void VulkanPotato::Detached(LogicalDevice* logicalDevice)
{
    m_renderPass->Detach(logicalDevice);

    for (PostProcess* postProcess : m_postProcess)
        postProcess->Detach(gVulkan.g_device);

    m_attached = false;
}
