#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Base/GraphNode.h"
#include "Renderer/Pass/Base/GraphBuilder.h"

// ref: FullScreenEffect.cpp, Mesh.cpp, PSKLoader.cpp
class CopyGraphNode : public GraphNode
{
public:
    CopyGraphNode() : GraphNode("copy") {}

protected:
    void Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams) override;
};
