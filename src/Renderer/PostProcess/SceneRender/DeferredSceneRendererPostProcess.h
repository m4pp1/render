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
    DeferredSceneRenderPostProcess(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, PassChain* passChain);

    void SetDeferredLights(const Light* lights, const size_t numLights);

protected:
    void Update(const TemplateData& templateData);
    void GatherPassSetups(const TemplateData& templateData, std::vector<PassSetup>& passSetups);
    void Render(Device* device, Material* material, const int callbackID);

private:
    void Attach();

    std::string m_diffuseName, m_normalName, m_specularName, m_positionName;
    std::string m_depthCopyName;
    std::string m_outputName;

    enum CallbackID
    {
        Callback_MainScene,
        Callback_Lighting,
    };

    struct VertConstantBuffer
    {
        DirectX::XMMATRIX       m_matInvProjection;
        DirectX::XMMATRIX       m_matProjection;
    } m_lightVertCB;
    PostProcess::UniformData m_lightVertUB;

    PipelineStateVariant m_mainPassPipelineStateVariant;
    PipelineStateVariant m_applyPassPipelineStateVariant;

    // ghastly hacks
    PassChain* m_passChain;
    bool m_attached;

    // lights
    static constexpr size_t MaxDeferredLights = 256;
    Light m_deferredLights[MaxDeferredLights];
    size_t m_numDeferredLights;

    // pipelines
#ifdef OPT_LIGHT_SCISSOR
    static constexpr size_t NumLightPass = 2;
    PipelineState* m_lightPipeline[NumLightPass];
#else
    PipelineState* m_lightPipeline;
#endif

    //
    Material* m_lightMaterial;

    // vertex buffers
    enum SphereID
    {
        SphereID_Regular,
        SphereID_Huge,
        
        num_SphereID
    };
    struct Sphere
    {
        size_t          m_numVertices;
        VertexBuffer*   m_vertexBuffer;
    } m_sphere[num_SphereID];
    LightingConfig  m_lightingConfig; // should not be global
};
