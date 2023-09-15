#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Base/GraphNode.h"

class ChromaticShiftGraphNode : public GraphNode
{
public:
    ChromaticShiftGraphNode();

protected:
    bool Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams) override;
    #ifndef GRAPH_BUILDER_DISABLE_LEGACY
    void GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups) override;
    #endif
    void Update(const TemplateData& templateData) override;

private:
    struct FragConstantBufferData
    {
        glm::vec2           m_bulge;
    };

    FragConstantBufferData m_fragCB;
    UniformData m_fragUB;
};
