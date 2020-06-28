#include "stdafx.h"
#include "Renderer/Pass/Effects/AntiAliasPass.h"
#include "RenderAPI/Device.h"

AntiAliasPass::AntiAliasPass()
    : Pass("AntiAlias")
{
    SetEnabled(false); // generally not worth enabling

    m_offsetScale = 0.55f;
    m_fragCB.m_extraBlur = 0.1f;

    m_fragUB.Init("cbEffect", &m_fragCB, sizeof(m_fragCB));

    RegisterRangedFloat("PostProc.AntiAlias.offsetScale", m_offsetScale, 0.01f, 1.0f);
    RegisterRangedFloat("PostProc.AntiAlias.extraBlur", m_fragCB.m_extraBlur, 0.0f, 2.0f);
}

void AntiAliasPass::GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups)
{
    SubPassSetup setup(templateData, "aa-apply");

    setup.AddFragColourPassInput("g_colourTexture", SubPassSetup::AttachmentNameSource);
    setup.AddFragDepthPassInput("g_normalTexture", "mainScene-normal"); // TODO: hack, pass scene name instead
    setup.AddColourOutput("aaTarget");

    setup.SetVertShader(Pass::VertShaderData("DeferredLightingVertex.hlsl"));
    setup.SetFragShader(Pass::FragShaderData("AntiAliasPixel.hlsl", &m_fragUB, "DEFERRED_LIGHTING,DEFERRED_LIGHTING_FLOAT_NORMALS")); // TODO: defines are a fudge

    setup.SetIsResult();

    subPassSetups.push_back(setup);
}

void AntiAliasPass::Update(const TemplateData& templateData, std::vector<AdditionalTransition>& additionalTransitions)
{
    Device* device = Device::Get(); // clunky, but pixel size is scaled by 'm_offsetScale'

    m_fragCB.m_pixelSize.x = 1.0f / (float)device->GetWidth() * m_offsetScale;
    m_fragCB.m_pixelSize.y = 1.0f / (float)device->GetHeight() * m_offsetScale;

    m_fragUB.m_dirty = true;
}
