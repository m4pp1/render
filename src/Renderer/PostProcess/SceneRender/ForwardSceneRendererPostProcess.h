#pragma once
#include "stdafx.h"
#include "Renderer/PostProcess/SceneRender/BaseSceneRendererPostProcess.h"
#include "Renderer/Scene/SceneRenderPass.h"
#include "RenderAPI/Device.h"

class ForwardSceneRenderPostProcess : public SceneRenderPostProcess
{
public:
    ForwardSceneRenderPostProcess(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, const bool hasSkyBox)
        : SceneRenderPostProcess(sceneName, format, downscale, depthName, hasSkyBox)
    {
    }

    void Render(Device* device, Material* material, const int callbackID)
    {
        if (!m_hasSkyBox)
            device->ClearCurrentDepthStencil();

        for (int pass = 0; pass < num_SceneRenderPass; ++pass)
        {
            ScopedDebugEvent scope(device, GetSceneRenderPassName((SceneRenderPass)pass));

            m_scene->RenderPass(device, (SceneRenderPass)pass);
        }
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
        if (!m_hasSkyBox)
            mainPassSetup.SetOutputLoadOp(PostProcess::LoadOp_Clear);
        mainPassSetup.ReduceSize(m_downscale);
        passSetups.push_back(mainPassSetup);
    }
};
