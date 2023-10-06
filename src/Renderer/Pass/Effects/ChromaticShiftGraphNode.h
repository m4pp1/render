#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Base/GraphNode.h"

class ChromaticShiftGraphNode : public GraphNode
{
public:
    ChromaticShiftGraphNode();

protected:
    void Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams) override;
    void Update(const TemplateData& templateData) override;

private:
    struct FragConstantBufferData
    {
        glm::vec2           m_bulge;
    };

    FragConstantBufferData m_fragCB;
    UniformData m_fragUB;
};
