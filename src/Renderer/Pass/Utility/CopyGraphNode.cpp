#include "stdafx.h"
#include "Renderer/Pass/Utility/CopyGraphNode.h"
#ifndef GRAPH_BUILDER_DISABLE_LEGACY
#include "Renderer/Pass/Base/GraphBuilderLegacy.h"
#endif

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
