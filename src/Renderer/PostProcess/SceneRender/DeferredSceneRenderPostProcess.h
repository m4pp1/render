#pragma once
#include "stdafx.h"
#include "Renderer/PostProcess/SceneRender/BaseSceneRenderPostProcess.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Core/Light/LightingConfig.h"

class PipelineState;
class Material;
class VertexBuffer;
class PassChain;

class DeferredSceneRenderPostProcess : public SceneRenderPostProcess
{
public:
    DeferredSceneRenderPostProcess(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, const bool hasSkyBox);

    void SetDeferredLights(const Light* lights, const size_t numLights);

protected:
    void GatherPassSetups(const TemplateData& templateData, std::vector<PassSetup>& passSetups);
    void Attach(Device* device);
    void Render(Device* device, Material* material, const int callbackID);
    void Detach();

private:
    void SetupGenericOutputPass(PassSetup& passSetup) const;
    void RenderLights(Device* device, Material* material);

    std::string m_diffuseName, m_normalName, m_specularName, m_positionName;
    std::string m_outputName;

    enum CallbackID
    {
        Callback_SkyBox,
        Callback_Opaque,
        Callback_Lighting,
        Callback_Transparent,
    };

    PipelineStateVariant m_stencilWritePipelineStateVariant;
    PipelineStateVariant m_mainPassPipelineStateVariant;
    PipelineStateVariant m_applyPassPipelineStateVariant;

    // lights
    static constexpr size_t MaxDeferredLights = 256;
    Light m_deferredLights[MaxDeferredLights];
    size_t m_numDeferredLights;

    // vertex buffers
    enum VBID
    {
        VBID_Quad,
        VBID_Regular,
        VBID_Huge,
        
        num_VBID
    };
    struct VB
    {
        size_t          m_numVertices;
        VertexBuffer*   m_vertexBuffer;
    } m_VB[num_VBID];

    // lighting configs
    enum LightingConfigID
    {
        LightingConfigID_Dir,
        LightingConfigID_Pos,

        num_LightingConfigID
    };
    LightingConfig  m_lightingConfig[num_LightingConfigID];

    // pipelines
    static constexpr size_t MaxLightPass = 2;
    enum PipeID
    {
        PipeID_PosQuad,
        PipeID_PosMesh,
        PipeID_DirQuad,

        num_PipeID
    };
    PipelineState* m_pipe[num_PipeID][MaxLightPass];

    //
    enum SortID
    {
        SortID_Directional,
        SortID_SmallPoint,
        SortID_LargePoint,

        num_sortID
    };
};
