// Forward lighting renders each object from every light
// this implementation only supports the handful of 'global lights'
// as we render each object, we light it by the supplied lights

#pragma once
#include "stdafx.h"
#include "Renderer/Pass/SceneRenderer/Shadow/ShadowReceiverSceneRendererPass.h"
#include "Renderer/Scene/SceneRenderPass.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Device.h"

class ForwardSceneRendererPass : public ShadowReceiverSceneRendererPass
{
public:
    ForwardSceneRendererPass(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, ShadowPassConfig* shadowPassConfig, const int sceneRendererFlags)
        : ShadowReceiverSceneRendererPass(sceneName, format, downscale, depthName, shadowPassConfig, sceneRendererFlags, 0)
        , m_shadowPassConfig(shadowPassConfig)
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

        if (m_shadowPassConfig)
            m_shadowPassConfig->ApplyToSubPassSetup(setup, m_pipelineStateVariant);

        setup.AddColourOutput(GetName(), BlendMode_None, HasSkyBox() ? LoadOp_DontCare : LoadOp_Clear);
        setup.AddDepthOutput(m_depthName);
        setup.SetRenderCallback(0);
        setup.SetIsResult();
        setup.SetStencilClear(true); // also force depth clear
        setup.ReduceSize(m_downscale);
        setup.SetPipelineStateVariant(m_pipelineStateVariant);
        subPassSetups.push_back(setup);
    }

private:
    PipelineStateVariant m_pipelineStateVariant;
    ShadowPassConfig* m_shadowPassConfig;
};
