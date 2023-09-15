#include "stdafx.h"
#include "Renderer/Pass/Utility/CopyGraphNode.h"
#ifndef GRAPH_BUILDER_DISABLE_LEGACY
#include "Renderer/Pass/Base/GraphBuilderLegacy.h"
#endif

bool CopyGraphNode::Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams)
{
#if 1
    GraphBuilder2::ResourceHandle hSource = builder.FindResourceByEnum(GraphBuilder2::StandardInputs::Source);
    GraphBuilder2::ResourceHandle hTarget = builder.CreateColourOutput("copyTarget", 1, 1); // TODO: not very reusable, using an explicit target name :P

    GraphBuilder2::PassSetup setup(builder);
    setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_colourTexture", hSource, ShaderType_Frag));
    setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(hTarget, GraphBuilder::LoadOp_DontCare));
    setup.SetVertShader("CopyVertex.hlsl");
    setup.SetFragShader("CopyPixel.hlsl");
    setup.m_isResult = true;
    builder.AddPass("copy", setup);

    return true;
#else
    return false;
#endif
}

#ifndef GRAPH_BUILDER_DISABLE_LEGACY
void CopyGraphNode::GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups)
{
    GraphBuilder::PassSetup setup(templateData, "copy");
    setup.AddFragColourPassInput("g_colourTexture", GraphBuilder::PassSetup::AttachmentNameSource);
    setup.AddColourOutput("copyTarget");
    setup.SetVertShader("CopyVertex.hlsl");
    setup.SetFragShader("CopyPixel.hlsl");
    setup.SetIsResult();
    passSetups.push_back(setup);
}
#endif
