#include "stdafx.h"
#include "Renderer/Pass/SceneRenderer/MainPass/ForwardSceneGraphNode.h"

static const int ForwardSceneRenderPassCullMask =
    (1 << SceneRenderPass_SkyBox) |
    (1 << SceneRenderPass_Opaque) |
    (1 << SceneRenderPass_Transparent);

ForwardSceneRendererPass::ForwardSceneRendererPass(
    const char* sceneName, GraphBuilder2::Scene scene,
    DeviceRenderTargetFormat format, int downscale, const char* depthName, ShadowCallback* shadowCallback, const int sceneRendererFlags)
    : ShadowReceiverSceneGraphNode(sceneName, scene, format, downscale, depthName, shadowCallback, sceneRendererFlags, 0, ForwardSceneRenderPassCullMask)
    , m_shadowCallback(shadowCallback)
{
}

void ForwardSceneRendererPass::RenderSubPass(Device* device, const RenderData& renderData)
{
    for (int pass = SceneRenderPass_SkyBox; pass < num_SceneRenderPass; ++pass) // note: skip SceneRenderPass_Shadow, which is handled elsewhere
    {
        ScopedDebugEvent scope(device, GetSceneRenderPassName((SceneRenderPass)pass));

        RenderScene(device, (SceneRenderPass)pass);
    }
}

void ForwardSceneRendererPass::Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams)
{
    GraphBuilder2::Scale outputScale = GraphBuilder2::Scale::FromDivisor(m_downscale);

    GraphBuilder2::ResourceHandle hOutput = builder.CreateColourOutput(GetName(), 1, 1, DeviceRenderTargetFormat_DefaultColourTarget, &outputScale);
    GraphBuilder2::ResourceHandle hDepth = CreateDepthOutput(builder, builderParams, true, &outputScale);

    builder.SetAlias(m_renderGraphScene, GraphBuilder2::SceneOutput::Final, hOutput);
    builder.SetAlias(m_renderGraphScene, GraphBuilder2::SceneOutput::Depth, hDepth);

    //
    GraphBuilder2::PassSetup setup;
    LoadOp loadOp = HasSkyBox() ? LoadOp::DontCare : LoadOp::Clear;
    setup.AddOutput(GraphBuilder2::OutputRef(hOutput, loadOp));
    setup.AddOutput(GraphBuilder2::OutputRef(hDepth, loadOp));
    setup.m_isResult = true;
    setup.m_depthStencil.m_stencilClear = true; // also force depth clear # TODO: afaics GraphPass::SetStateHash() is what would use this, but the code is #if'd out
    ///setup.ReduceSize(m_downscale); [obsolete]
    setup.m_pipelineStateVariant = &m_pipelineStateVariant;
    setup.m_callbackID = 0;

    if (m_shadowCallback)
        m_shadowCallback->ApplyToSubPassSetupAndVariant(builder, builderParams, setup, m_pipelineStateVariant);

    builder.AddPass(GetName(), setup);
}
