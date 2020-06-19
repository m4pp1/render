#include "stdafx.h"
#include "Renderer/Pass/Pass.h"

class StubPass : public Pass
{
public:
    StubPass()
        : Pass("StubPass")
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
