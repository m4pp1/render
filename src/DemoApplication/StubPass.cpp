#include "stdafx.h"
#include "DemoApplication/StubPass.h"

void StubPass::Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams)
{
    GraphBuilder2::ResourceHandle hImage = builder.CreateFileInput("base/default.png");
    GraphBuilder2::ResourceHandle hOutput = builder.CreateColourOutput("stubTarget", 1, 1);

    GraphBuilder2::PassSetup setup;
    setup.AddInput(GraphBuilder2::InputRef("g_colourTexture", hImage, ShaderType_Frag));
    setup.AddOutput(GraphBuilder2::OutputRef(hOutput, LoadOp::DontCare));
    setup.SetVertShader("StubVertex.hlsl");
    setup.SetFragShader("StubPixel.hlsl");
    setup.m_isResult = true;
    builder.AddPass("copy", setup);
}
