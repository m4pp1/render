#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Base/GraphNode.h"

class ToonShaderGraphNode : public GraphNode
{
public:
    ToonShaderGraphNode(Device* device);

protected:
    bool Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams) override;
    #ifndef GRAPH_BUILDER_DISABLE_LEGACY
    void GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups) override;
    #endif
    void Attach(Device* device) override { UpdateScreenSize(device); }
    void Update(const TemplateData& templateData) override;

private:
    void UpdateScreenSize(Device* device);

    static const char*      g_randomTextureFilename;

    struct OutlineConstantBuffer
    {
        glm::vec2           m_pixelSize;    // TODO: probably this should be a in a global cbuffer
        float               m_normalMult;
        float               m_depthMult;
        float               m_outlineThreshold;
    };

    OutlineConstantBuffer   m_outlineCB;
    UniformData             m_outlineUB;
};
