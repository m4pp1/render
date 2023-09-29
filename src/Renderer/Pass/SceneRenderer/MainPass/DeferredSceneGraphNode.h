#pragma once
#include "stdafx.h"
#include "Renderer/Pass/SceneRenderer/Shadow/ShadowReceiverSceneGraphNode.h"
#include "Renderer/Pass/SceneRenderer/MainPass/DeferredLighting/StencilLighting.h"
#include "Renderer/Pass/SceneRenderer/MainPass/DeferredLighting/TiledLighting.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Base/Pass/LoadOp.h"

// TODO: we need to support this in ForwardSceneRenderer too
enum VelocityFormat : int
{
    VelocityFormat_None,
    VelocityFormat_U8,
    VelocityFormat_U16,
};

enum DeferredLightingType
{
    DeferredLightingType_Tiled,     // forward+ style tiled
    DeferredLightingType_Stencil    // legacy stencil
};

class DeferredSceneGraphNode : public ShadowReceiverSceneGraphNode
{
public:
    DeferredSceneGraphNode(
        const char* sceneName, GraphBuilder2::Scene scene,
        DeviceRenderTargetFormat format, int downscale, const char* depthName, ShadowCallback* shadowCallback,
        const int sceneRendererFlags,
        const DeferredLightingType deferredLightingType,
        const VelocityFormat velocityFormat);
    ~DeferredSceneGraphNode();

protected:
    bool Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams) override;
    #ifndef GRAPH_BUILDER_DISABLE_LEGACY
    void GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups) override;
    #endif
    void Attach(Device* device) override;
    void RenderSubPass(Device* device, const RenderData& renderData) override;
    void Detach(Device* device) override;

private:
    #ifdef GRAPH_BUILDER_DISABLE_LEGACY
    #else
    void SetupGenericOutputPass(GraphBuilder::PassSetup& passSetup, const LoadOp loadOp = LoadOp::DontCare) const;
    #endif

    std::string m_diffuseName, m_normalName, m_specularName, m_positionName, m_tilesName, m_velocityName;
    std::string m_outputName;
    ShadowCallback* m_shadowCallback;

    DeferredPassSetupData m_data;

    enum CallbackID
    {
        Callback_SkyBox,
        Callback_GenerateTiliedLighting,
        Callback_Opaque,
        Callback_MainResolve,
        Callback_StencilResolve,
        Callback_Transparent,
    };

    PipelineStateVariant m_skyboxPipelineStateVariant;
    PipelineStateVariant m_stencilWritePipelineStateVariant;
    PipelineStateVariant m_mainPassPipelineStateVariant;
    PipelineStateVariant m_applyPassPipelineStateVariant;

    //
    StencilLighting m_stencilLighting;
    TiledLighting m_tiledLighting;

    //
    DeferredLightingType m_deferredLightingType;
    VelocityFormat m_velocityFormat;
    DeviceRenderTargetFormat m_velocityRenderTargetFormat;
    bool m_writeVelocity, m_writeVelocityInSkyBox;
};
