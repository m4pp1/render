#pragma once
#include "stdafx.h"
#include "Renderer/Pass/SceneRenderer/MainPass/DeferredLighting/CommonLighting.h"
#include "Renderer/Pass/Base/GraphNode.h"
#include "RenderAPI/Core/Light/Light.h"
#include "RenderAPI/Core/Light/LightingConfig.h"

class VertexBuffer;

class StencilLighting
{
public:
    StencilLighting();

    void AddMainPassSetups(const char* sceneName, const DeferredPassSetupData& data, GraphBuilder2::Builder& builder, const int postCallbackID);
    #ifndef GRAPH_BUILDER_DISABLE_LEGACY
    void AddMainPassSetups(const char* sceneName, const DeferredPassSetupData& data, const GraphNode::TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups, const int postCallbackID);
    #endif

    void Attach(Device* device);
    void Render(Device* device, const GraphNode::RenderData& renderData, const Light* lights, const size_t numLights);
    void Detach(Device* device);

private:
    void CopyDeferredLightsAndSort(const Light* lights, const size_t numLights);
    void RenderDeferredLights(Device* device, Material* material);

private:
    // lights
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
    static const glm::vec3 s_quadVertexBuffer[4];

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