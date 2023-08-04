#include "stdafx.h"
#include "Renderer/Pass/Base/GraphNode.h"

class StubPass : public GraphNode
{
public:
    StubPass()
        : GraphNode("StubPass")
    {
    }

    void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups) override
    {
        SubPassSetup setup(templateData, "copy");
        setup.AddFragFileInput("g_colourTexture", "texture.jpg");
        setup.AddColourOutput("stubTarget");
        setup.SetVertShader("StubVertex.hlsl");
        setup.SetFragShader("StubPixel.hlsl");
        setup.SetIsResult();
        subPassSetups.push_back(setup);
    }
};
