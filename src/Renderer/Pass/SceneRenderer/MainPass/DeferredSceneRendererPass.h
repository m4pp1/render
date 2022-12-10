#pragma once
#include "stdafx.h"
#include "Renderer/Pass/SceneRenderer/Shadow/ShadowReceiverSceneRendererPass.h"
#include "Renderer/Pass/SceneRenderer/MainPass/DeferredLighting/StencilLighting.h"
#include "Renderer/Pass/SceneRenderer/MainPass/DeferredLighting/TiledLighting.h"
#include "RenderAPI/Base/State/PipelineState.h"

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

class DeferredSceneRendererRenderPass : public ShadowReceiverSceneRendererPass
{
public:
    DeferredSceneRendererRenderPass(
        const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, ShadowPassConfig* shadowPassConfig,
        const int sceneRendererFlags,
        const DeferredLightingType deferredLightingType,
        const VelocityFormat velocityFormat);
    ~DeferredSceneRendererRenderPass();

protected:
    void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups) override;
    void Attach(Device* device) override;
    void Render(Device* device, const RenderData& renderData) override;
    void Detach(Device* device) override;

private:
    void SetupGenericOutputPass(SubPassSetup& passSetup, const LoadOp loadOp = LoadOp_DontCare) const;

    std::string m_diffuseName, m_normalName, m_specularName, m_positionName, m_tilesName, m_velocityName;
    std::string m_outputName;
    ShadowPassConfig* m_shadowPassConfig;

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
