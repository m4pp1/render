#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Base/GraphNode.h"

class GodRaysGraphNode : public GraphNode
{
public:
    GodRaysGraphNode();

    void SetSunVars(const glm::vec3& sunPosition, const float sunRadius) { m_sunPosition = sunPosition; m_sunRadius = sunRadius; }

protected:
    bool Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams) override;
    #ifndef GRAPH_BUILDER_DISABLE_LEGACY
    void GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups) override;
    #endif
    void Begin(Device* device) override;

private:
    void UpdateOcclusionConstantBuffer(Device* device);
    void UpdateOcclusionVertexBuffer(const glm::matrix& viewProj, const float cameraAspect);
    void UpdateGlowConstantBuffer(const glm::matrix& viewProj);

    VertexData          m_buildOcclusionVertexData;
    Vertex              m_buildOcclusionVertices[4];

    struct MaskConstantBufferData
    {
        glm::vec2               m_screenSize;
    };
    UniformData                 m_maskUB;
    MaskConstantBufferData      m_maskCB;

    struct GlowPixelConstantBufferData
    {
        glm::vec2           m_sunPositionScreen;
        float               m_exposure;
        float               m_padding;
        glm::vec3           m_colour;
    };

    glm::vec3           m_sunPosition;
    float               m_sunRadius;

    UniformData                 m_glowUB;
    GlowPixelConstantBufferData m_glowCB;
    float                       m_sunGlareScale;
};
