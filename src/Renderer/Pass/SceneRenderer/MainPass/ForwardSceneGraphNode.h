// Forward lighting renders each object from every light
// this implementation only supports the handful of 'global lights'
// as we render each object, we light it by the supplied lights

#pragma once
#include "stdafx.h"
#include "Renderer/Pass/SceneRenderer/Shadow/ShadowReceiverSceneGraphNode.h"
#include "Renderer/Pass/Base/GraphBuilder.h"
//#ifndef GRAPH_BUILDER_DISABLE_LEGACY
#include "Renderer/Pass/Base/GraphBuilderLegacy.h"
//#endif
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
#if 1
    // new
    bool Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams) override
    {
        GraphBuilder2::Builder::OutputScale outputScale;
        outputScale.m_builderParamsDivisor = m_downscale;

        GraphBuilder2::ResourceHandle hOutput = builder.CreateColourOutput(GetName(), 1, 1, DeviceRenderTargetFormat_DefaultColourTarget, &outputScale);

        // could use builder.GetDepth(), or pass BuildParams and it's one of the globals
        // also for the shadow scene, when we have parallelism, it should use it's own depth buffer
        // [EDIT]: it does, use m_depthName
        GraphBuilder2::ResourceHandle hDepth = builder.FindResourceByEnum(GraphBuilder2::StandardInputs::Depth);
        if (m_depthName != GraphBuilder::PassSetup::AttachmentNameDepth)
            hDepth = builder.CreateDepthOutput(m_depthName, &outputScale);

        GraphBuilder2::PassSetup setup(builderParams.m_templateData);
        GraphBuilder::LoadOp loadOp = HasSkyBox() ? GraphBuilder::LoadOp_DontCare : GraphBuilder::LoadOp_Clear;
        setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(hOutput, loadOp));
        setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(hDepth, loadOp));
        setup.m_isResult = true;
        setup.m_stencilClear = true; // also force depth clear # TODO: afaics GraphPass::SetStateHash() is what would use this, but the code is #if'd out
        ///setup.ReduceSize(m_downscale); [obsolete]
        setup.m_pipelineStateVariant = &m_pipelineStateVariant;
        setup.m_callbackID = 0;

        if (m_shadowCallback)
            m_shadowCallback->ApplyToSubPassSetupAndVariant(builder, setup, m_pipelineStateVariant);

        builder.AddPass(GetName(), setup);

        return true;
    }
#endif

    #ifndef GRAPH_BUILDER_DISABLE_LEGACY
    // old
    void GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups) override
    {
        GraphBuilder::PassSetup setup(templateData, GetName());

        if (m_shadowCallback)
            m_shadowCallback->ApplyToSubPassSetupAndVariant(setup, m_pipelineStateVariant);

        setup.AddColourOutput(GetName(), BlendMode_None, HasSkyBox() ? GraphBuilder::LoadOp_DontCare : GraphBuilder::LoadOp_Clear);
        setup.AddDepthOutput(m_depthName);
        setup.SetRenderCallback(0);
        setup.SetIsResult();
        setup.SetStencilClear(true); // also force depth clear
        setup.ReduceSize(m_downscale);
        setup.SetPipelineStateVariant(m_pipelineStateVariant);
        passSetups.push_back(setup);
    }
    #endif

private:
    PipelineStateVariant m_pipelineStateVariant;
    ShadowCallback* m_shadowCallback;
};
