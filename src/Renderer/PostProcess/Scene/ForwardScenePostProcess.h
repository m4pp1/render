// Forward lighting renders each object from every light
// this implementation only supports the handful of 'global lights'
// as we render each object, we light it by the supplied lights

#pragma once
#include "stdafx.h"
#include "Renderer/PostProcess/Scene/BaseScenePostProcess.h"
#include "Renderer/Scene/SceneRenderPass.h"
#include "RenderAPI/Device.h"

class ForwardSceneRenderPostProcess : public ScenePostProcess
{
public:
    ForwardSceneRenderPostProcess(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, const bool hasSkyBox)
        : ScenePostProcess(sceneName, format, downscale, depthName, hasSkyBox, 0)
    {
    }

    void Render(Device* device, const RenderData& renderData)
    {
        for (int pass = 0; pass < num_SceneRenderPass; ++pass)
        {
            ScopedDebugEvent scope(device, GetSceneRenderPassName((SceneRenderPass)pass));

            RenderScene(device, (SceneRenderPass)pass);
        }
    }

protected:
    void GatherPassSetups(const TemplateData& templateData, std::vector<PassSetup>& passSetups)
    {
        PassSetup mainPassSetup(templateData, GetName());
        mainPassSetup.AddColourOutput(GetName());
        mainPassSetup.AddDepthOutput(m_depthName);
        mainPassSetup.SetRenderCallback(0);
        mainPassSetup.SetIsResult();
        if (!m_hasSkyBox)
            mainPassSetup.SetOutputLoadOp(PostProcess::LoadOp_Clear);
        mainPassSetup.ReduceSize(m_downscale);
        passSetups.push_back(mainPassSetup);
    }
};
