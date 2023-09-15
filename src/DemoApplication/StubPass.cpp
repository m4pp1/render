#include "stdafx.h"
#include "DemoApplication/StubPass.h"
#ifndef GRAPH_BUILDER_DISABLE_LEGACY
#include "Renderer/Pass/Base/GraphBuilderLegacy.h"
#endif

bool StubPass::Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams)
{
#if 1
    GraphBuilder2::ResourceHandle hImage = builder.CreateFileInput("texture.jpg");
    GraphBuilder2::ResourceHandle hOutput = builder.CreateColourOutput("stubTarget", 1, 1);

    GraphBuilder2::PassSetup setup(builder);
    setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_colourTexture", hImage, ShaderType_Frag));
    setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(hOutput, GraphBuilder::LoadOp_DontCare));
    setup.SetVertShader("StubVertex.hlsl");
    setup.SetFragShader("StubPixel.hlsl");
    setup.m_isResult = true;
    builder.AddPass("copy", setup);

    return true;
#else
    return false;
#endif
}

#ifndef GRAPH_BUILDER_DISABLE_LEGACY
void StubPass::GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups)
{
    GraphBuilder::PassSetup setup(templateData, "copy");
    setup.AddFragFileInput("g_colourTexture", "texture.jpg");
    setup.AddColourOutput("stubTarget");
    setup.SetVertShader("StubVertex.hlsl");
    setup.SetFragShader("StubPixel.hlsl");
    setup.SetIsResult();
    passSetups.push_back(setup);
}
#endif
