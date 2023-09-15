#include "stdafx.h"
#include "DemoApplication/StubPass.h"
#ifndef GRAPH_BUILDER_DISABLE_LEGACY
#include "Renderer/Pass/Base/GraphBuilderLegacy.h"
#endif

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
