#include "stdafx.h"
#include "Renderer/Pass/Effects/ChromaticShiftGraphNode.h"
#include "Renderer/Pass/Base/GraphBuilder.h"
#ifndef GRAPH_BUILDER_DISABLE_LEGACY
#include "Renderer/Pass/Base/GraphBuilderLegacy.h"
#endif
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

bool ChromaticShiftGraphNode::Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams)
{
#if 1
    GraphBuilder2::ResourceHandle hSource = builder.FindResourceByEnum(GraphBuilder2::StandardInputs::Source);
    GraphBuilder2::ResourceHandle hOutput = builder.CreateColourOutput("csTarget", 1, 1); // TODO: if you use a previous pass name (eg. ssaoTarget) this breaks << probably breaks in a new way post-GraphBuilder2 ;)

    {
        GraphBuilder2::PassSetup setup(builder);
        setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_colourTexture", hSource, ShaderType_Frag));
        setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(hOutput, GraphBuilder::LoadOp_DontCare));
        setup.SetVertShader(GraphBuilder::VertShaderData("CopyVertex.hlsl"));
        setup.SetFragShader(GraphBuilder::FragShaderData("ChromaticShiftPixel.hlsl", &m_fragUB));
        setup.m_isResult = true;
        builder.AddPass("cs-apply", setup);
    }

    return true;
#else
    return false;
#endif
}

#ifndef GRAPH_BUILDER_DISABLE_LEGACY
void ChromaticShiftGraphNode::GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups)
{
    GraphBuilder::PassSetup setup(templateData, "cs-apply");

    setup.AddFragColourPassInput("g_colourTexture", GraphBuilder::PassSetup::AttachmentNameSource);
    setup.AddColourOutput("csTarget"); // TODO: if you use a previous pass name (eg. ssaoTarget) this breaks

    setup.SetVertShader(GraphBuilder::VertShaderData("CopyVertex.hlsl"));
    setup.SetFragShader(GraphBuilder::FragShaderData("ChromaticShiftPixel.hlsl", &m_fragUB));

    setup.SetIsResult();

    passSetups.push_back(setup);
}
#endif

void ChromaticShiftGraphNode::Update(const TemplateData& templateData)
{
    m_fragUB.m_dirty = true;
}
