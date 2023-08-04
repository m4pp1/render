#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Base/GraphNode.h"

// ref: FullScreenEffect.cpp, Mesh.cpp, PSKLoader.cpp
class CopyGraphNode : public GraphNode
{
public:
    CopyGraphNode() : GraphNode("copy") {}

protected:
    void GatherPassSetups(const TemplateData& templateData, std::vector<PassSetup>& passSetups) override
    {
        PassSetup setup(templateData, "copy");
        setup.AddFragColourPassInput("g_colourTexture", PassSetup::AttachmentNameSource);
        setup.AddColourOutput("copyTarget");
        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader("CopyPixel.hlsl");
        setup.SetIsResult();
        passSetups.push_back(setup);
    }
};
