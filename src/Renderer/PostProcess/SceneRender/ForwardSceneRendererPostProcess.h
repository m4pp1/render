#pragma once
#include "stdafx.h"
#include "Renderer/PostProcess/SceneRender/BaseSceneRendererPostProcess.h"

class ForwardSceneRenderPostProcess : public SceneRenderPostProcess
{
public:
    ForwardSceneRenderPostProcess(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName)
        : SceneRenderPostProcess(sceneName, format, downscale, depthName)
    {
    }

protected:
    void GatherPassSetups(const TemplateData& templateData, std::vector<PassSetup>& passSetups)
    {
        PassSetup mainPassSetup(templateData, GetName());
        mainPassSetup.AddColourOutput(GetName());
        mainPassSetup.AddDepthOutput(m_depthName);
        mainPassSetup.SetRenderCallback(0);
        mainPassSetup.SetIsMainPass();
        mainPassSetup.SetIsResult();
        mainPassSetup.SetDoesNotWriteAllPixels(); // unless we have a working skybox, can't guarantee we write all pixels
        mainPassSetup.ReduceSize(m_downscale);
        passSetups.push_back(mainPassSetup);
    }
};
