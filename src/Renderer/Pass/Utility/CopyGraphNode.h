#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Base/GraphNode.h"

// ref: FullScreenEffect.cpp, Mesh.cpp, PSKLoader.cpp
class CopyGraphNode : public GraphNode
{
public:
    CopyGraphNode() : GraphNode("copy") {}

protected:
    void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups) override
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
