#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Base/GraphNode.h"

class AntiAliasGraphNode : public GraphNode
{
public:
    AntiAliasGraphNode();

protected:
    bool Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams) override;
    #ifndef GRAPH_BUILDER_DISABLE_LEGACY
    void GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups) override;
    #endif
    void Update(const TemplateData& templateData) override;

private:
    struct FragConstantBufferData
    {
        glm::vec2           m_pixelSize;
        float               m_extraBlur;
    };

    float m_offsetScale;
    FragConstantBufferData m_fragCB;
    UniformData m_fragUB;
};
