#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Base/GraphNode.h"
#include "Renderer/Pass/Base/GraphBuilder.h"

// ref: FullScreenEffect.cpp, Mesh.cpp, PSKLoader.cpp
class CopyGraphNode : public GraphNode
{
public:
    CopyGraphNode() : GraphNode("copy") {}

protected:
    #ifndef GRAPH_BUILDER_DISABLE_LEGACY
    void GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups) override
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
};
