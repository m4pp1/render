#include "stdafx.h"
#include "Renderer/Pass/Effects/BloomGraphNode.h"
#include "Renderer/Pass/Base/GraphBuilder.h"

BloomGraphNode::BloomGraphNode()
    : GraphNode("Bloom")
{
    for (size_t subPass = 0; subPass < num_BlurSubPass; ++subPass)
    {
        m_blurVertUB[subPass].Init("cbEffect", &m_blurVertCB[subPass], sizeof(m_blurVertCB[subPass]));
        m_blurFragUB[subPass].Init("cbEffect", &m_blurFragCB[subPass], sizeof(m_blurFragCB[subPass]));
    }

    RegisterRangedFloat("PostProc.Bloom.Value", m_blurFragCB[BlurSubPass_V].m_multiplier, 0, 2);
}

void BloomGraphNode::Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams)
{
    GraphBuilder2::ResourceHandle hSource = builderParams.GetSource();
    
    GraphBuilder2::Scale outputScale = GraphBuilder2::Scale::FromDivisor(downScale);

    GraphBuilder2::ResourceHandle hScaleOutput = builder.CreateColourOutput("bloom-scale", 1, 1, DeviceRenderTargetFormat_ARGB_U8, &outputScale);
    GraphBuilder2::ResourceHandle hHBlurOutput = builder.CreateColourOutput("bloom-hblur", 1, 1, DeviceRenderTargetFormat_R_Float, &outputScale);
    GraphBuilder2::ResourceHandle hVBlurOutput = builder.CreateColourOutput("bloom-vblur", 1, 1, DeviceRenderTargetFormat_R_Float, &outputScale);

    // hSource -> hReduceOutput
    {
        GraphBuilder2::PassSetup setup;
        setup.AddInput(GraphBuilder2::InputRef("g_colourTexture", hSource, ShaderType_Frag));
        setup.AddOutput(GraphBuilder2::OutputRef(                 hScaleOutput, LoadOp::DontCare));
        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader("CopyPixel.hlsl");
        builder.AddPass("bloom-reduce", setup);
    }

    // hReduceOutput -> hHBlurOutput
    {
        GraphBuilder2::PassSetup setup;
        setup.AddInput(GraphBuilder2::InputRef("g_colourTexture", hScaleOutput, ShaderType_Frag));
        setup.AddOutput(GraphBuilder2::OutputRef(                 hHBlurOutput, LoadOp::DontCare));
        setup.SetVertShader(GraphBuilder2::ShaderData("BlurVertex.hlsl", &m_blurVertUB[BlurSubPass_H]));
        setup.SetFragShader(GraphBuilder2::ShaderData("BlurPixel.hlsl",  &m_blurFragUB[BlurSubPass_H]));
        builder.AddPass("bloom-hblur", setup);
    }

    // hHBlurOutput -> hVBlurOutput
    {
        GraphBuilder2::PassSetup setup;
        setup.AddInput(GraphBuilder2::InputRef("g_colourTexture", hHBlurOutput, ShaderType_Frag));
        setup.AddOutput(GraphBuilder2::OutputRef(                 hVBlurOutput, LoadOp::DontCare));
        setup.SetVertShader(GraphBuilder2::ShaderData("BlurVertex.hlsl", &m_blurVertUB[BlurSubPass_V]));
        setup.SetFragShader(GraphBuilder2::ShaderData("BlurPixel.hlsl" , &m_blurFragUB[BlurSubPass_V]));
        builder.AddPass("bloom-vblur", setup);
    }

    // ADD hVBlurOutput -> hSource
    {
        GraphBuilder2::PassSetup setup;
        setup.AddInput(GraphBuilder2::InputRef("g_colourTexture", hVBlurOutput, ShaderType_Frag));
        setup.AddOutput(GraphBuilder2::OutputRef(                 hSource, LoadOp::Load, BlendMode_Add));
        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader(GraphBuilder2::ShaderData("CopyPixel.hlsl", nullptr, "COPY_RRR"));
        setup.m_isResult = true;
        builder.AddPass("bloom-add", setup);
    }
}

void BloomGraphNode::Update(const TemplateData& templateData)
{
    unsigned int width = templateData.m_width / downScale;
    unsigned int height = templateData.m_height / downScale;

    // this uses output width (per original shader), you'd think it should use input width?
    m_blurVertCB[BlurSubPass_H].m_pixelSize.x = 1.0f * (1.0f / width);
    m_blurVertCB[BlurSubPass_H].m_pixelSize.y = 0.0f * (1.0f / height);
    m_blurFragCB[BlurSubPass_H].m_multiplier = 1.0f;
    m_blurFragCB[BlurSubPass_H].m_mask = glm::vec3(1, 1, 1);

    m_blurVertCB[BlurSubPass_V].m_pixelSize.x = 0.0f * (1.0f / width);
    m_blurVertCB[BlurSubPass_V].m_pixelSize.y = 1.0f * (1.0f / height);
    m_blurFragCB[BlurSubPass_V].m_multiplier = 0.35f;
    m_blurFragCB[BlurSubPass_V].m_mask = glm::vec3(1, 1, 1);//DirectX::XMFLOAT3(1, 0, 0);

    // TODO: probably caller should call us once when it gathers samples to
    for (size_t pass = 0; pass < num_BlurSubPass; ++pass)
    {
        m_blurVertUB[pass].m_dirty = true;
        m_blurFragUB[pass].m_dirty = true;
    }
}
