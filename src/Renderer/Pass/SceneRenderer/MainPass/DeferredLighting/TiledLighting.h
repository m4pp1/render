#pragma once
#include "stdafx.h"
#include "Renderer/Pass/SceneRenderer/MainPass/DeferredLighting/CommonLighting.h"
#include "Renderer/Pass/Base/GraphNode.h"
#include "RenderAPI/Core/Light/DeviceLight.h"

class TiledLighting
{
public:
    TiledLighting(const char* sceneName);

    void AddEarlyPassSetup(GraphBuilder2::Builder& builder, const int preCallbackID);
    void AddMainPassSetups(const DeferredPassSetupData& data, GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams);

    #ifndef GRAPH_BUILDER_DISABLE_LEGACY
    void AddEarlyPassSetup(const char* sceneName, const GraphNode::TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups, const int preCallbackID);
    void AddMainPassSetups(const char* sceneName, const DeferredPassSetupData& data, const GraphNode::TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups);
    #endif

    void Render(Device* device, const GraphNode::RenderData& renderData, const Light* lights, const size_t numLights);

private:
    void FillTiles(Device* device, const GraphNode::RenderData& renderData, const Light* lights, const size_t numLights);

private:
    std::string m_sceneName;
    std::string m_tilesName;
    GraphBuilder2::ResourceHandle m_hTile;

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
    GraphNode::UniformData m_lightDataUB;

    int m_lightIndex[MaxLightIndex];
    DeviceLight m_light[MaxLights];
    GraphNode::StorageData m_lightIndexSB;
    GraphNode::StorageData m_lightSB;
};
