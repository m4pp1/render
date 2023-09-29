#include "stdafx.h"
#include "Renderer/Pass/SceneRenderer/SceneGraphNode.h"
#include "Renderer/Pass/Base/GraphBuilder.h"

GraphBuilder2::ResourceHandle SceneGraphNode::CreateDepthOutput(
    GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams, bool allowNull, const GraphBuilder2::Scale* outputScale, uint numLayers)
{
    if (m_depthName)
    {
        // potentially we could use m_downscale instead of outputScale, but this needs to be overridable and we have enough parameters already
        return builder.CreateDepthOutput(m_depthName, 1, numLayers, outputScale);
    }
    else
    {
        assert(allowNull);
        return builderParams.GetDepth();
    }
}
