#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanPotato.h"
#include "RenderAPI/Vulkan/Derived/VulkanRenderPass.h"
#include "RenderAPI/Vulkan/Vulkan.h"

VulkanPotato* VulkanPotato::s_mainPotato = nullptr;

VulkanPotato::VulkanPotato(const ResourceName& name, const bool isMain)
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
        m_renderPass->m_targetsSwapChain = true;
        s_mainPotato = this;
    }

    gVulkan.RegisterAttachable(this);
}

VulkanPotato::~VulkanPotato()
{
    gVulkan.UnregisterAttachable(this);

    if (s_mainPotato == this)
        s_mainPotato = nullptr;

    delete m_renderPass;
}

VkRenderPass VulkanPotato::GetMainVkRenderPass()
{
    assert(s_mainPotato);
    return s_mainPotato->m_renderPass->GetVkRenderPass();
}

void VulkanPotato::Begin()
{
    m_renderPass->Begin(gVulkan.m_acquiredImageIndex, gVulkan.m_swapChain.GetExtent(), gVulkan.m_currCommandBuffer);
}

void VulkanPotato::End()
{
    m_renderPass->End(gVulkan.m_currCommandBuffer);
}

void VulkanPotato::Attached(LogicalDevice* logicalDevice, const SwapChain& swapChain)
{
    // so VulkanRenderPass::StaticAttach() isn't required any more
    // - however, its Attach() methods would need to get hold of gVulkan.m_swapChain
    // - this also implies some virtual funcs in RenderPass: Attach() and Detach()
    //   which feels clunky
    // so, the other option i guess is to hide the Potato functionality inside the renderer
    m_renderPass->Attach(logicalDevice, swapChain);
}

void VulkanPotato::Detached(LogicalDevice* logicalDevice)
{
    m_renderPass->Detach(logicalDevice);
}
