#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanPotato.h"
#include "RenderAPI/Vulkan/Derived/VulkanRenderPass.h"
#include "RenderAPI/Vulkan/Derived/PostProcess/VulkanPostProcessStack.h"
#include "RenderAPI/Base/Pass/PostProcess.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "System/Log.h"

VulkanPotato::VulkanPotato(const ResourceName& name, const bool isMain)
    : m_name(name.m_text)
    , m_isMain(isMain)
    , m_attached(false)
{
    RenderPassSetup passSetup;
    //if (isMain)
    //    passSetup.m_transitionOutputToRead = true; // HACK! we know bloom's next reference to this texture is a read
    m_renderPass = VulkanRenderPass::CreateRenderPass(name, passSetup, nullptr);

    gVulkan.RegisterAttachable(this);

    m_postProcessStack = new VulkanPostProcessStack;
}

VulkanPotato::~VulkanPotato()
{
    delete m_postProcessStack;

    gVulkan.UnregisterAttachable(this);

    delete m_renderPass;
}

void VulkanPotato::AddPostProcess(PostProcess* postProcess)
{
    assert(!m_attached);
    m_postProcessStack->Add(postProcess);
}

void VulkanPotato::Begin()
{
    Log("Begin potato: %s\n", m_name.c_str());

    m_renderPass->Begin(gVulkan.m_acquiredImageIndex, gVulkan.m_swapChain.GetExtent(), gVulkan.m_currCommandBuffer);
}

void VulkanPotato::PostProcessAndEnd()
{
    // End() first, assumption being that no PostProces can work from the main render pass (which is incorrect)
    m_renderPass->End(gVulkan.m_currCommandBuffer);

    m_postProcessStack->Render(gVulkan.g_device, gVulkan.m_acquiredImageIndex);
}

void VulkanPotato::Attached(LogicalDevice* logicalDevice, const SwapChain& swapChain)
{
    bool hasPostProcess = m_postProcessStack->HasItems();

    m_renderPass->Attach(logicalDevice, swapChain, gVulkan.m_swapChain.GetExtent(), (m_isMain && !hasPostProcess), nullptr, nullptr);

    m_postProcessStack->Attach(m_renderPass, swapChain, m_isMain);

    m_attached = true;
}

void VulkanPotato::Detached(LogicalDevice* logicalDevice)
{
    m_renderPass->Detach(logicalDevice);

    m_postProcessStack->Detach();

    m_attached = false;
}
