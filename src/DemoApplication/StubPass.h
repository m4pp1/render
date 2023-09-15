#include "stdafx.h"
#include "Renderer/Pass/Base/GraphNode.h"
#include "Renderer/Pass/Base/GraphBuilder.h"

class StubPass : public GraphNode
{
public:
    StubPass()
        : GraphNode("Stub")
    {
    }

    #ifndef GRAPH_BUILDER_DISABLE_LEGACY
    void GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups) override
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
};
