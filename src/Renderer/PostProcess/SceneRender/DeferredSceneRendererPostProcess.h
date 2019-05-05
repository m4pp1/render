#pragma once
#include "stdafx.h"
#include "Renderer/PostProcess/SceneRender/BaseSceneRendererPostProcess.h"
#include "RenderAPI/Base/State/PipelineState.h"

class DeferredSceneRenderPostProcess : public SceneRenderPostProcess
{
public:
    DeferredSceneRenderPostProcess(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName);

protected:
    void Update(const TemplateData& templateData);
    void GatherPassSetups(const TemplateData& templateData, std::vector<PassSetup>& passSetups);

private:
    std::string m_diffuseName, m_normalName, m_specularName, m_positionName;

    struct VertConstantBuffer
    {
        DirectX::XMMATRIX       m_matInvProjection;
    } m_lightVertCB;
    PostProcess::UniformData m_lightVertUB;

    PipelineStateVariant m_mainPassPipelineStateVariant;
    PipelineStateVariant m_applyPassPipelineStateVariant;
};
