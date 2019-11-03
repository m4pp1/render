#pragma once
#include "stdafx.h"
#include "Renderer/PostProcess/Scene/BaseScenePostProcess.h"
#include "Renderer/PostProcess/Scene/DeferredLighting/StencilLighting.h"
#include "Renderer/PostProcess/Scene/DeferredLighting/TiledLighting.h"

class DeferredScenePostProcess : public ScenePostProcess
{
public:
    DeferredScenePostProcess(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, const bool hasSkyBox);
    ~DeferredScenePostProcess();

protected:
    void GatherPassSetups(const TemplateData& templateData, std::vector<PassSetup>& passSetups);
    void Attach(Device* device);
    void Render(Device* device, const RenderData& renderData);
    void Detach();

private:
    void SetupGenericOutputPass(PassSetup& passSetup) const;

    std::string m_diffuseName, m_normalName, m_specularName, m_positionName, m_tilesName;
    std::string m_outputName;

    enum CallbackID
    {
        Callback_Custom = 0,
        Callback_SkyBox,
        Callback_Opaque,
        Callback_Transparent,
    };

    PipelineStateVariant m_stencilWritePipelineStateVariant;
    PipelineStateVariant m_mainPassPipelineStateVariant;
    PipelineStateVariant m_applyPassPipelineStateVariant;

    //
    StencilLighting m_stencilLighting;
    TiledLighting m_tiledLighting;
};
