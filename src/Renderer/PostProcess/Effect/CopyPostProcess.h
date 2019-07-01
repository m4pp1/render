#pragma once
#include "stdafx.h"
#include "Renderer/PostProcess/Base/PostProcess.h"

// ref: FullScreenEffect.cpp, Mesh.cpp, PSKLoader.cpp
// TODO: per RenderPass, we shouldn't really be aware of swapIndex
class CopyPostProcess : public PostProcess
{
public:
    CopyPostProcess() : PostProcess("copy") {}

protected:
    void GatherPassSetups(const TemplateData& templateData, std::vector<PassSetup>& passSetups)
    {
        PassSetup passSetup(templateData, "copy");
        passSetup.AddFragColourPassInput("g_colourTexture", PassSetup::AttachmentNameSource);
        passSetup.AddColourOutput("copyTarget");
        passSetup.SetVertShader("CopyVertex.hlsl");
        passSetup.SetFragShader("CopyPixel.hlsl");
        passSetup.SetIsResult();
        passSetups.push_back(passSetup);
    }
};
