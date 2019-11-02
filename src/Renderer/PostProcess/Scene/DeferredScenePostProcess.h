#pragma once
#include "stdafx.h"
#include "Renderer/PostProcess/Scene/BaseScenePostProcess.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Core/Light/LightingConfig.h"
#include "RenderAPI/Core/Light/DeviceLight.h"

class PipelineState;
class Material;
class VertexBuffer;
class PassChain;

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
    void FillTiles(Device* device, const RenderData& renderData);
    void CopyDeferredLightsAndSort();
    void RenderDeferredLights(Device* device, Material* material);

    std::string m_diffuseName, m_normalName, m_specularName, m_positionName, m_tilesName;
    std::string m_outputName;

    enum CallbackID
    {
        Callback_FillTiles,
        Callback_SkyBox,
        Callback_Opaque,
        Callback_StencilLighting,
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

    // tiled lighting
    unsigned int m_tilesX, m_tilesY;
    const unsigned int m_tilesZ = 16;

    // probably a couple of structured buffers would be more flexible, but this will do for now
    static const size_t MaxLightIndex = 4096; // TODO: no need for this to be in .h ;)
    static const size_t MaxLights = 256;
    struct Int4 // arrays get padded to int4 size anyway
    {
        int         m_value[4];
    };
    struct LightData
    {
        float       m_zNear, m_zFar;//float       m_zScale, m_zBias;
        float       m_pad1, m_pad2;

        //Int4        m_index[MaxLightIndex];
        //DeviceLight m_light[MaxLights];
    };
    LightData m_lightData;
    PostProcess::UniformData m_lightDataUB;

    int m_lightIndex[MaxLightIndex];
    DeviceLight m_light[MaxLights];
    PostProcess::StorageData m_lightIndexSB;
    PostProcess::StorageData m_lightSB;
};
