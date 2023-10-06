#include "stdafx.h"
#include "Renderer/Pass/Effects/ChromaticShiftGraphNode.h"
#include "Renderer/Pass/Base/GraphBuilder.h"
#include "RenderAPI/Device.h"

ChromaticShiftGraphNode::ChromaticShiftGraphNode()
    : GraphNode("ChromaticShift")
{
    SetEnabled(false);

    m_fragCB.m_bulge.x = 1.0f;
    m_fragCB.m_bulge.y = 1.0f;

    m_fragUB.Init("cbEffect", &m_fragCB, sizeof(m_fragCB));

    RegisterRangedFloat("PostProc.ChromaticShift.R", m_fragCB.m_bulge.x, 0, 2);
    RegisterRangedFloat("PostProc.ChromaticShift.B", m_fragCB.m_bulge.y, 0, 2);
}

void ChromaticShiftGraphNode::Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams)
{
    GraphBuilder2::ResourceHandle hSource = builderParams.GetSource();
    GraphBuilder2::ResourceHandle hOutput = builder.CreateColourOutput("csTarget", 1, 1); // TODO: if you use a previous pass name (eg. ssaoTarget) this breaks << probably breaks in a new way post-GraphBuilder2 ;)

    {
        GraphBuilder2::PassSetup setup;
        setup.AddInput(GraphBuilder2::InputRef("g_colourTexture", hSource, ShaderType_Frag));
        setup.AddOutput(GraphBuilder2::OutputRef(hOutput, LoadOp::DontCare));
        setup.SetVertShader(GraphBuilder2::ShaderData("CopyVertex.hlsl"));
        setup.SetFragShader(GraphBuilder2::ShaderData("ChromaticShiftPixel.hlsl", &m_fragUB));
        setup.m_isResult = true;
        builder.AddPass("cs-apply", setup);
    }
}

void ChromaticShiftGraphNode::Update(const TemplateData& templateData)
{
    m_fragUB.m_dirty = true;
}
