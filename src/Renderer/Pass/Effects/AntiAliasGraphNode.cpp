#include "stdafx.h"
#include "Renderer/Pass/Effects/AntiAliasGraphNode.h"
#include "Renderer/Pass/Base/GraphBuilder.h"
#ifndef GRAPH_BUILDER_DISABLE_LEGACY
#include "Renderer/Pass/Base/GraphBuilderLegacy.h"
#endif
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

bool AntiAliasGraphNode::Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams)
{
#if 1
    GraphBuilder2::ResourceHandle hSource = builder.FindResourceByEnum(GraphBuilder2::StandardInputs::Source);
    GraphBuilder2::ResourceHandle hNormal = builder.FindResourceByName("mainScene-normal"); // TODO: hack, pass scene name instead
    GraphBuilder2::ResourceHandle hOutput = builder.CreateColourOutput("aaTarget", 1, 1);

    GraphBuilder2::PassSetup setup(builder);
    setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_colourTexture", hSource, ShaderType_Frag));
    setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_normalTexture", hNormal, ShaderType_Frag));
    setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(hOutput, GraphBuilder::LoadOp_DontCare));
    setup.SetVertShader(GraphBuilder::VertShaderData("DeferredLightingVertex.hlsl"));
    setup.SetFragShader(GraphBuilder::FragShaderData("AntiAliasPixel.hlsl", &m_fragUB, "DEFERRED_LIGHTING,DEFERRED_LIGHTING_FLOAT_NORMALS")); // TODO: defines are a fudge
    setup.m_isResult = true;
    builder.AddPass("aa-apply", setup);

    return true;
#else
    return false;
#endif
}

#ifndef GRAPH_BUILDER_DISABLE_LEGACY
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
#endif

void AntiAliasGraphNode::Update(const TemplateData& templateData)
{
    Device* device = Device::Get(); // clunky, but pixel size is scaled by 'm_offsetScale'

    m_fragCB.m_pixelSize.x = 1.0f / (float)device->GetWidth() * m_offsetScale;
    m_fragCB.m_pixelSize.y = 1.0f / (float)device->GetHeight() * m_offsetScale;

    m_fragUB.m_dirty = true;
}
