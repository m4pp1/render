#pragma once
#include "stdafx.h"
#include "Renderer/PostProcess/SceneRender/BaseSceneRendererPostProcess.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Core/Light/LightingConfig.h"

class PipelineState;
class Material;
class VertexBuffer;
class PassChain;

class DeferredSceneRenderPostProcess : public SceneRenderPostProcess
{
public:
    DeferredSceneRenderPostProcess(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, const bool hasSkyBox, PassChain* passChain);

    void SetDeferredLights(const Light* lights, const size_t numLights);

protected:
    void GatherPassSetups(const TemplateData& templateData, std::vector<PassSetup>& passSetups);
    void Render(Device* device, Material* material, const int callbackID);

private:
    void SetupGenericOutputPass(PassSetup& passSetup) const;
    void Attach();
    void RenderLights(Device* device);

    std::string m_diffuseName, m_normalName, m_specularName, m_positionName;
    std::string m_depthCopyName;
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

    // ghastly hacks
    PassChain* m_passChain;
    bool m_attached;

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
    Material* m_lightMaterial;
};
