#include "stdafx.h"
#include "Renderer/Pass/Effects/ChromaticShiftPass.h"
#include "RenderAPI/Device.h"

ChromaticShiftPass::ChromaticShiftPass()
    : Pass("ChromaticShift")
{
    SetEnabled(false);

    m_fragCB.m_bulge.x = 1.0f;
    m_fragCB.m_bulge.y = 1.0f;

    m_fragUB.Init("cbEffect", &m_fragCB, sizeof(m_fragCB));

    RegisterRangedFloat("PostProc.ChromaticShift.R", m_fragCB.m_bulge.x, 0, 2);
    RegisterRangedFloat("PostProc.ChromaticShift.B", m_fragCB.m_bulge.y, 0, 2);
}

void ChromaticShiftPass::GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups)
{
    SubPassSetup setup(templateData, "cs-apply");

    setup.AddFragColourPassInput("g_colourTexture", SubPassSetup::AttachmentNameSource);
    setup.AddColourOutput("csTarget"); // TODO: if you use a previous pass name (eg. ssaoTarget) this breaks

    setup.SetVertShader(Pass::VertShaderData("CopyVertex.hlsl"));
    setup.SetFragShader(Pass::FragShaderData("ChromaticShiftPixel.hlsl", &m_fragUB));

    setup.SetIsResult();

    subPassSetups.push_back(setup);
}

void ChromaticShiftPass::Update(const TemplateData& templateData, std::vector<AdditionalTransition>& additionalTransitions)
{
    m_fragUB.m_dirty = true;
}
