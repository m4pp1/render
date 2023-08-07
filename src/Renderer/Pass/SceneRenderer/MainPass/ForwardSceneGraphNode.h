// Forward lighting renders each object from every light
// this implementation only supports the handful of 'global lights'
// as we render each object, we light it by the supplied lights

#pragma once
#include "stdafx.h"
#include "Renderer/Pass/SceneRenderer/Shadow/ShadowReceiverSceneGraphNode.h"
#include "Renderer/Pass/Base/GraphBuilder.h"
#include "Renderer/Scene/SceneRenderPass.h"
#include "Renderer/Pass/Base/GraphBuilder.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Device.h"

class ForwardSceneRendererPass : public ShadowReceiverSceneGraphNode
{
public:
    ForwardSceneRendererPass(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, ShadowCallback* shadowCallback, const int sceneRendererFlags)
        : ShadowReceiverSceneGraphNode(sceneName, format, downscale, depthName, shadowCallback, sceneRendererFlags, 0)
        , m_shadowCallback(shadowCallback)
    {
    }

    void RenderSubPass(Device* device, const RenderData& renderData) override
    {
        for (int pass = SceneRenderPass_SkyBox; pass < num_SceneRenderPass; ++pass) // note: skip SceneRenderPass_Shadow, which is handled elsewhere
        {
            ScopedDebugEvent scope(device, GetSceneRenderPassName((SceneRenderPass)pass));

            RenderScene(device, (SceneRenderPass)pass);
        }
    }

protected:
    void GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups) override
    {
        GraphBuilder::PassSetup setup(templateData, GetName());

        if (m_shadowCallback)
            m_shadowCallback->ApplyToSubPassSetup(setup, m_pipelineStateVariant);

        setup.AddColourOutput(GetName(), BlendMode_None, HasSkyBox() ? GraphBuilder::LoadOp_DontCare : GraphBuilder::LoadOp_Clear);
        setup.AddDepthOutput(m_depthName);
        setup.SetRenderCallback(0);
        setup.SetIsResult();
        setup.SetStencilClear(true); // also force depth clear
        setup.ReduceSize(m_downscale);
        setup.SetPipelineStateVariant(m_pipelineStateVariant);
        passSetups.push_back(setup);
    }

private:
    PipelineStateVariant m_pipelineStateVariant;
    ShadowCallback* m_shadowCallback;
};
