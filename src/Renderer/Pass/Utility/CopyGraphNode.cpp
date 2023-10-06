#include "stdafx.h"
#include "Renderer/Pass/Utility/CopyGraphNode.h"

void CopyGraphNode::Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams)
{
    GraphBuilder2::ResourceHandle hSource = builderParams.GetSource();
    GraphBuilder2::ResourceHandle hTarget = builder.CreateColourOutput("copyTarget", 1, 1); // TODO: not very reusable, using an explicit target name :P

    GraphBuilder2::PassSetup setup;
    setup.AddInput(GraphBuilder2::InputRef("g_colourTexture", hSource, ShaderType_Frag));
    setup.AddOutput(GraphBuilder2::OutputRef(hTarget, LoadOp::DontCare));
    setup.SetVertShader("CopyVertex.hlsl");
    setup.SetFragShader("CopyPixel.hlsl");
    setup.m_isResult = true;
    builder.AddPass("copy", setup);
}
