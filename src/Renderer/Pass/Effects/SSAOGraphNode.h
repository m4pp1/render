#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Base/GraphNode.h"

class SSAOGraphNode : public GraphNode
{
public:
    SSAOGraphNode(Device* device, const bool startEnabled);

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

    struct PixelConstantBuffer
    {
        glm::float2         g_screenSize;
        glm::float2         g_randomTextureSize;
        float               g_scale;
        float               g_bias;
        float               g_sampleRadius;
        float               g_intensity;
    };

    PixelConstantBuffer m_pixelCB;
    UniformData         m_pixelUB;
};
