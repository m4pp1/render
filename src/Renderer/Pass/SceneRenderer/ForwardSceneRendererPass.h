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
        for (int pass = SceneRenderPass_SkyBox; pass < num_SceneRenderPass; ++pass) // note: skip SceneRenderPass_Shadow, which is handled elsewhere
        {
            ScopedDebugEvent scope(device, GetSceneRenderPassName((SceneRenderPass)pass));

            RenderScene(device, (SceneRenderPass)pass);
        }
    }

protected:
    void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups)
    {
        SubPassSetup setup(templateData, GetName());
        setup.AddColourOutput(GetName(), BlendMode_None, m_hasSkyBox ? LoadOp_DontCare : LoadOp_Clear);
        setup.AddDepthOutput(m_depthName);
        setup.SetRenderCallback(0);
        setup.SetIsResult();
        setup.SetStencilClear(true); // also force depth clear
        setup.ReduceSize(m_downscale);
        subPassSetups.push_back(setup);
    }
};
