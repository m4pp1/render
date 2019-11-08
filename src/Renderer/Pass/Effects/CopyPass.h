#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Pass.h"

// ref: FullScreenEffect.cpp, Mesh.cpp, PSKLoader.cpp
// TODO: per RenderPass, we shouldn't really be aware of swapIndex
class CopyPass : public Pass
{
public:
    CopyPass() : Pass("copy") {}

protected:
    void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups)
    {
        SubPassSetup setup(templateData, "copy");
        setup.AddFragColourPassInput("g_colourTexture", SubPassSetup::AttachmentNameSource);
        setup.AddColourOutput("copyTarget");
        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader("CopyPixel.hlsl");
        setup.SetIsResult();
        subPassSetups.push_back(setup);
    }
};
