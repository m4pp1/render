// Forward lighting renders each object from every light
// this implementation only supports the handful of 'global lights'
// as we render each object, we light it by the supplied lights

#pragma once
#include "stdafx.h"
#include "Renderer/Pass/SceneRenderer/SceneRendererPass.h"
#include "Renderer/Scene/SceneRenderPass.h"
#include "RenderAPI/Device.h"

class ForwardSceneRendererRenderPass : public SceneRendererPass
{
public:
    ForwardSceneRendererRenderPass(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, const bool hasSkyBox)
        : SceneRendererPass(sceneName, format, downscale, depthName, hasSkyBox, 0)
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
    void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups)
    {
        SubPassSetup setup(templateData, GetName());
        setup.AddColourOutput(GetName());
        setup.AddDepthOutput(m_depthName);
        setup.SetRenderCallback(0);
        setup.SetIsResult();
        if (!m_hasSkyBox)
            setup.SetOutputLoadOp(Pass::LoadOp_Clear);
        setup.SetStencilClear(true); // also force depth clear
        setup.ReduceSize(m_downscale);
        subPassSetups.push_back(setup);
    }
};
