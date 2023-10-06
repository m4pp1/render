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

    void Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams) override;
};
