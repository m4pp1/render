// Forward lighting renders each object from every light
// this implementation only supports the handful of 'global lights'
// as we render each object, we light it by the supplied lights

#pragma once
#include "stdafx.h"
#include "Renderer/Pass/SceneRenderer/SceneRendererPass.h"
#include "Renderer/Scene/SceneRenderPass.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Device.h"

class ForwardSceneRendererRenderPass : public SceneRendererPass
{
public:
    ForwardSceneRendererRenderPass(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, const char* shadowName, const bool hasSkyBox)
        : SceneRendererPass(sceneName, format, downscale, depthName, hasSkyBox, 0)
        , m_shadowName(shadowName)
    {
        if (m_shadowName)
            m_pipelineStateVariant.m_additionalDefines[ShaderType_Frag].push_back(ShaderDefine("USE_SHADOWS", "1"));
    }

    void Render(Device* device, const RenderData& renderData)
    {
        device->PushPipelineStateVariant(m_pipelineStateVariant);

        for (int pass = SceneRenderPass_SkyBox; pass < num_SceneRenderPass; ++pass) // note: skip SceneRenderPass_Shadow, which is handled elsewhere
        {
            ScopedDebugEvent scope(device, GetSceneRenderPassName((SceneRenderPass)pass));

            RenderScene(device, (SceneRenderPass)pass);
        }

        device->PopPipelineStateVariant();
    }

protected:
    void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups)
    {
        SubPassSetup setup(templateData, GetName());

        if (m_shadowName)
        {
            // explicitly adding a pass input will ensure the image has been transitioned properly by PassChain
            // we don't need to pass a custom sampler, the one ShadowSceneRendererRenderPass will be used instead
            setup.AddFragDepthPassInput("g_shadowTexture", m_shadowName, nullptr, true);
        }

        setup.AddColourOutput(GetName(), BlendMode_None, m_hasSkyBox ? LoadOp_DontCare : LoadOp_Clear);
        setup.AddDepthOutput(m_depthName);
        setup.SetRenderCallback(0);
        setup.SetShadowReceivePass();
        setup.SetIsResult();
        setup.SetStencilClear(true); // also force depth clear
        setup.ReduceSize(m_downscale);
        subPassSetups.push_back(setup);
    }

private:
    PipelineStateVariant m_pipelineStateVariant;
    const char* m_shadowName;
};
