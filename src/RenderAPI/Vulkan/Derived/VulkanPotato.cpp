#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanPotato.h"
#include "RenderAPI/Vulkan/Derived/VulkanRenderPass.h"
#include "RenderAPI/Vulkan/Derived/PostProcess/VulkanPostProcessStack.h"
#include "RenderAPI/Base/Pass/PostProcess.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "System/Log.h"

class DummyPostProcess : public PostProcess
{
public:
    DummyPostProcess()
    {
    }

protected:
    const char* GatherPassSetups(const TemplateData& templateData, std::vector<PassSetup>& passSetups)
    {
        PostProcess::PassSetup mainPassSetup(templateData, "render");
        mainPassSetup.m_outputs.push_back("scene_colour");
        mainPassSetup.m_isResult = true;
        mainPassSetup.m_isMainPass = true;
        mainPassSetup.m_useDepthStencil = true;
        passSetups.push_back(mainPassSetup);

        return "main";
    }
};

std::vector<VulkanPotato*> VulkanPotato::s_allPotatos;

VulkanPotato::VulkanPotato(const ResourceName& name, const bool isMain)
    : m_name(name.m_text)
    , m_postProcessStack(new VulkanPostProcessStack)
    , m_isMain(isMain)
    , m_attached(false)
{
    m_postProcessStack->Setup_AddPostProcess(new DummyPostProcess);

    s_allPotatos.push_back(this);
}

VulkanPotato::~VulkanPotato()
{
    delete m_postProcessStack;

    std::vector<VulkanPotato*>::iterator iter = std::find(s_allPotatos.begin(), s_allPotatos.end(), this);
    assert(iter != s_allPotatos.end());
    s_allPotatos.erase(iter);
}

void VulkanPotato::AddPostProcess(PostProcess* postProcess)
{
    assert(!m_attached);
    m_postProcessStack->Setup_AddPostProcess(postProcess);
}

void VulkanPotato::StaticAttach()
{
    for (VulkanPotato* potato : s_allPotatos)
        potato->Attached();
}

void VulkanPotato::StaticDetach()
{
    for (VulkanPotato* potato : s_allPotatos)
        potato->Detached();
}

void VulkanPotato::Attached()
{
    m_mainPass = m_postProcessStack->Attach(gVulkan.m_swapChain, m_isMain);

    m_attached = true;
}

void VulkanPotato::Detached()
{
    m_postProcessStack->Detach();

    m_attached = false;
}

void VulkanPotato::Begin()
{
    gVulkan.MarkerBegin(m_name.c_str());

    m_mainPass->Begin(gVulkan.g_device);//m_mainPass->Begin(gVulkan.m_acquiredImageIndex, gVulkan.m_swapChain.GetExtent(), gVulkan.m_currCommandBuffer);
}

void VulkanPotato::PostProcessAndEnd()
{
    // End() first, assumption being that no PostProces can work from the main render pass (which is incorrect)
    m_mainPass->End(gVulkan.g_device);//m_mainPass->End(gVulkan.m_currCommandBuffer);

    m_postProcessStack->Render(gVulkan.g_device, gVulkan.m_acquiredImageIndex);

    gVulkan.MarkerEnd();
}

