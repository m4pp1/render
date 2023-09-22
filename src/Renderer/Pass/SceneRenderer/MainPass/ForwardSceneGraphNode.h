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
    ForwardSceneRendererPass(const char* sceneName, GraphBuilder2::Scene scene, 
        DeviceRenderTargetFormat format, int downscale, const char* depthName, ShadowCallback* shadowCallback, const int sceneRendererFlags);

    void RenderSubPass(Device* device, const RenderData& renderData) override;

protected:
    #if 1 // new
    bool Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams) override;
    #endif

    #ifndef GRAPH_BUILDER_DISABLE_LEGACY // old
    void GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups) override;
    #endif

private:
    PipelineStateVariant m_pipelineStateVariant;
    ShadowCallback* m_shadowCallback;
};
