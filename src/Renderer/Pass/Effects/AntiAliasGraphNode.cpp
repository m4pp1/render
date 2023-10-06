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

void AntiAliasGraphNode::Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams)
{
    GraphBuilder2::ResourceHandle hSource = builderParams.GetSource();
    GraphBuilder2::ResourceHandle hNormal = builderParams.GetSceneAlias(GraphBuilder2::Scene::Main, GraphBuilder2::SceneOutput::DeferredNormals);
    GraphBuilder2::ResourceHandle hOutput = builder.CreateColourOutput("aaTarget", 1, 1);

    GraphBuilder2::PassSetup setup;
    setup.AddInput(GraphBuilder2::InputRef("g_colourTexture", hSource, ShaderType_Frag));
    setup.AddInput(GraphBuilder2::InputRef("g_normalTexture", hNormal, ShaderType_Frag));
    setup.AddOutput(GraphBuilder2::OutputRef(hOutput, LoadOp::DontCare));
    setup.SetVertShader(GraphBuilder2::ShaderData("DeferredLightingVertex.hlsl"));
    setup.SetFragShader(GraphBuilder2::ShaderData("AntiAliasPixel.hlsl", &m_fragUB, "DEFERRED_LIGHTING,DEFERRED_LIGHTING_FLOAT_NORMALS")); // TODO: defines are a fudge
    setup.m_isResult = true;
    builder.AddPass("aa-apply", setup);
}

void AntiAliasGraphNode::Update(const TemplateData& templateData)
{
    Device* device = Device::Get(); // clunky, but pixel size is scaled by 'm_offsetScale'

    m_fragCB.m_pixelSize.x = 1.0f / (float)device->GetWidth() * m_offsetScale;
    m_fragCB.m_pixelSize.y = 1.0f / (float)device->GetHeight() * m_offsetScale;

    m_fragUB.m_dirty = true;
}
