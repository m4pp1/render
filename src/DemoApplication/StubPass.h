#include "stdafx.h"
#include "Renderer/Pass/Base/GraphNode.h"
#include "Renderer/Pass/Base/GraphBuilder.h"

class StubPass : public GraphNode
{
public:
    StubPass()
        : GraphNode("Stub")
    {
    }

    bool Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams) override;
    #ifndef GRAPH_BUILDER_DISABLE_LEGACY
    void GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups) override;
    #endif
};
