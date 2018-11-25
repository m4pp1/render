#include "stdafx.h"
#include "RenderAPI/Core/PostProcess/Potato.h"
#include "RenderAPI/Core/PostProcess/PassChain.h"
#include "RenderAPI/Core/PostProcess/PostProcess.h"
#include "RenderAPI/Base/Pass/RenderPass.h"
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

std::vector<Potato*> Potato::s_allPotatos;

Potato::Potato(const ResourceName& name, const bool isMain)
    : m_name(name.m_text)
    , m_postProcessStack(new PassChain)
    , m_isMain(isMain)
    , m_attached(false)
{
    m_postProcessStack->Setup_AddPostProcess(new DummyPostProcess);

    s_allPotatos.push_back(this);
}

Potato::~Potato()
{
    delete m_postProcessStack;

    std::vector<Potato*>::iterator iter = std::find(s_allPotatos.begin(), s_allPotatos.end(), this);
    assert(iter != s_allPotatos.end());
    s_allPotatos.erase(iter);
}

void Potato::AddPostProcess(PostProcess* postProcess)
{
    assert(!m_attached);
    m_postProcessStack->Setup_AddPostProcess(postProcess);
}

void Potato::StaticAttach()
{
    for (Potato* potato : s_allPotatos)
        potato->Attached();
}

void Potato::StaticDetach()
{
    for (Potato* potato : s_allPotatos)
        potato->Detached();
}

void Potato::Attached()
{
    m_mainPass = m_postProcessStack->Attach(gVulkan.m_swapChain, m_isMain);

    m_attached = true;
}

void Potato::Detached()
{
    m_postProcessStack->Detach();

    m_attached = false;
}

void Potato::Begin()
{
    gVulkan.MarkerBegin(m_name.c_str());

    m_mainPass->Begin(gVulkan.g_device);
}

void Potato::PostProcessAndEnd()
{
    // End() first, assumption being that no PostProces can work from the main render pass (which is incorrect)
    m_mainPass->End(gVulkan.g_device);

    m_postProcessStack->Render(gVulkan.g_device, gVulkan.m_acquiredImageIndex);

    gVulkan.MarkerEnd();
}

