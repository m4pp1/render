#include "stdafx.h"
#include "Renderer/Pass/Base/GraphNode.h"

class StubPass : public GraphNode
{
public:
    StubPass()
        : GraphNode("Stub")
    {
    }

    void GatherPassSetups(const TemplateData& templateData, std::vector<PassSetup>& passSetups) override
    {
        PassSetup setup(templateData, "copy");
        setup.AddFragFileInput("g_colourTexture", "texture.jpg");
        setup.AddColourOutput("stubTarget");
        setup.SetVertShader("StubVertex.hlsl");
        setup.SetFragShader("StubPixel.hlsl");
        setup.SetIsResult();
        passSetups.push_back(setup);
    }
};
