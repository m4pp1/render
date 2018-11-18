#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanPotato.h"
#include "RenderAPI/Vulkan/Derived/VulkanRenderPass.h"
#include "RenderAPI/Base/Pass/PostProcess.h"
#include "RenderAPI/Vulkan/Vulkan.h"

VulkanPotato* VulkanPotato::s_mainPotato = nullptr;

VulkanPotato::VulkanPotato(const ResourceName& name, const bool isMain)
    : m_attached(false)
{
    RenderPassSetup passSetup;

    if (isMain)
    {
        // tbh hack: we should really be able to decide if it's final pass later, but we need this to decide on the present format
        // probably if we defer the pass creation too, we could avoid this
        passSetup.m_finalPass = true; 
    }

    m_renderPass = VulkanRenderPass::CreateRenderPass(name, passSetup);

    if (isMain)
    {
        //m_renderPass->m_targetsSwapChain = true;
        s_mainPotato = this;
    }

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

    if (s_mainPotato == this)
        s_mainPotato = nullptr;

    delete m_renderPass;
}

void VulkanPotato::AddPostProcess(PostProcess* postProcess)
{
    assert(!m_attached);
    m_postProcess.push_back(postProcess);
}

/*VkRenderPass VulkanPotato::GetMainVkRenderPass()
{
    assert(s_mainPotato);
    return s_mainPotato->m_renderPass->GetVkRenderPass();
}*/

void VulkanPotato::Begin()
{
    m_renderPass->Begin(gVulkan.m_acquiredImageIndex, gVulkan.m_swapChain.GetExtent(), gVulkan.m_currCommandBuffer);
}

void VulkanPotato::End()
{
    // End() first, assumption being that no PostProces can work from the main render pass (which is incorrect)
    m_renderPass->End(gVulkan.m_currCommandBuffer);

    for (PostProcess* postProcess : m_postProcess)
        postProcess->Render(gVulkan.g_device, gVulkan.m_acquiredImageIndex);
}

void VulkanPotato::Attached(LogicalDevice* logicalDevice, const SwapChain& swapChain)
{
    // so VulkanRenderPass::StaticAttach() isn't required any more
    // - however, its Attach() methods would need to get hold of gVulkan.m_swapChain
    // - this also implies some virtual funcs in RenderPass: Attach() and Detach()
    //   which feels clunky
    // so, the other option i guess is to hide the Potato functionality inside the renderer
    bool hasPostProcess = (m_postProcess.size() != 0);
    bool isMainPotato = (this == s_mainPotato);

    m_renderPass->Attach(logicalDevice, swapChain, (isMainPotato && !hasPostProcess), nullptr);

    VulkanRenderPass* prev = m_renderPass;
    for (size_t i = 0; i < m_postProcess.size(); ++i)
    {
        PostProcess* postProcess = m_postProcess[i];
        bool isFinal = isMainPotato && (i == m_postProcess.size() - 1);

        postProcess->Attach(gVulkan.g_device, isFinal, prev);

        prev = (VulkanRenderPass*)postProcess->m_renderPass;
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
