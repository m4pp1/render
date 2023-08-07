#include "stdafx.h"
#include "Renderer/Pass/Effects/AntiAliasGraphNode.h"
#include "Renderer/Pass/Base/GraphBuilder.h"
#include "RenderAPI/Device.h"

AntiAliasGraphNode::AntiAliasGraphNode()
    : GraphNode("AntiAlias")
{
    SetEnabled(false); // generally not worth enabling

    m_offsetScale = 0.55f;
    m_fragCB.m_extraBlur = 0.1f;

    m_fragUB.Init("cbEffect", &m_fragCB, sizeof(m_fragCB));

    RegisterRangedFloat("PostProc.AntiAlias.offsetScale", m_offsetScale, 0.01f, 1.0f);
    RegisterRangedFloat("PostProc.AntiAlias.extraBlur", m_fragCB.m_extraBlur, 0.0f, 2.0f);
}

void AntiAliasGraphNode::GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups)
{
    GraphBuilder::PassSetup setup(templateData, "aa-apply");

    setup.AddFragColourPassInput("g_colourTexture", GraphBuilder::PassSetup::AttachmentNameSource);
    setup.AddFragDepthPassInput("g_normalTexture", "mainScene-normal"); // TODO: hack, pass scene name instead
    setup.AddColourOutput("aaTarget");

    setup.SetVertShader(GraphBuilder::VertShaderData("DeferredLightingVertex.hlsl"));
    setup.SetFragShader(GraphBuilder::FragShaderData("AntiAliasPixel.hlsl", &m_fragUB, "DEFERRED_LIGHTING,DEFERRED_LIGHTING_FLOAT_NORMALS")); // TODO: defines are a fudge

    setup.SetIsResult();

    passSetups.push_back(setup);
}

void AntiAliasGraphNode::Update(const TemplateData& templateData)
{
    Device* device = Device::Get(); // clunky, but pixel size is scaled by 'm_offsetScale'

    m_fragCB.m_pixelSize.x = 1.0f / (float)device->GetWidth() * m_offsetScale;
    m_fragCB.m_pixelSize.y = 1.0f / (float)device->GetHeight() * m_offsetScale;

    m_fragUB.m_dirty = true;
}
