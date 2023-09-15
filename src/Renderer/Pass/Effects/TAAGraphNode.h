#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Base/GraphNode.h"

class View;

class TAAGraphNode : public GraphNode
{
public:
    static const bool VelocityU8 = true;

    TAAGraphNode(View* view);

protected:
    bool Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams) override;
    #ifndef GRAPH_BUILDER_DISABLE_LEGACY
    void GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups) override;
    #endif
    void Attach(Device* device) override;
    void Update(const TemplateData& templateData) override;

private:
    struct FragConstantBufferData
    {
        float   m_blurMaxSpeed;
        float   m_jitterMaxDist;
    };

    View* m_view;
    uint32_t m_frame;
    bool m_evenFrame, m_oddFrame;

    UniformData m_UB;
    FragConstantBufferData m_CB;
};
