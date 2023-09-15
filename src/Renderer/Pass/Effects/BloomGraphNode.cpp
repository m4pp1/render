#include "stdafx.h"
#include "Renderer/Pass/Effects/BloomGraphNode.h"
#include "Renderer/Pass/Base/GraphBuilder.h"
#ifndef GRAPH_BUILDER_DISABLE_LEGACY
#include "Renderer/Pass/Base/GraphBuilderLegacy.h"
#endif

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

bool BloomGraphNode::Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams)
{
#if 1
    GraphBuilder2::ResourceHandle hSource = builder.FindResourceByEnum(GraphBuilder2::StandardInputs::Source);
    
    GraphBuilder2::Builder::OutputScale outputScale;
    outputScale.m_builderParamsDivisor = downScale;

    GraphBuilder2::ResourceHandle hScaleOutput = builder.CreateColourOutput("bloom-scale", 1, 1, DeviceRenderTargetFormat_ARGB_U8, &outputScale);
    GraphBuilder2::ResourceHandle hHBlurOutput = builder.CreateColourOutput("bloom-hblur", 1, 1, DeviceRenderTargetFormat_R_Float, &outputScale);
    GraphBuilder2::ResourceHandle hVBlurOutput = builder.CreateColourOutput("bloom-vblur", 1, 1, DeviceRenderTargetFormat_R_Float, &outputScale);

    // hSource -> hReduceOutput
    {
        GraphBuilder2::PassSetup setup(builder);
        setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_colourTexture", hSource, ShaderType_Frag));
        setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(                 hScaleOutput, GraphBuilder::LoadOp_DontCare));
        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader("CopyPixel.hlsl");
        builder.AddPass("bloom-reduce", setup);
    }

    // hReduceOutput -> hHBlurOutput
    {
        GraphBuilder2::PassSetup setup(builder);
        setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_colourTexture", hScaleOutput, ShaderType_Frag));
        setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(                 hHBlurOutput, GraphBuilder::LoadOp_DontCare));
        setup.SetVertShader(GraphBuilder::VertShaderData("BlurVertex.hlsl", &m_blurVertUB[BlurSubPass_H]));
        setup.SetFragShader(GraphBuilder::FragShaderData("BlurPixel.hlsl",  &m_blurFragUB[BlurSubPass_H]));
        builder.AddPass("bloom-hblur", setup);
    }

    // hHBlurOutput -> hVBlurOutput
    {
        GraphBuilder2::PassSetup setup(builder);
        setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_colourTexture", hHBlurOutput, ShaderType_Frag));
        setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(                 hVBlurOutput, GraphBuilder::LoadOp_DontCare));
        setup.SetVertShader(GraphBuilder::VertShaderData("BlurVertex.hlsl", &m_blurVertUB[BlurSubPass_V]));
        setup.SetFragShader(GraphBuilder::FragShaderData("BlurPixel.hlsl" , &m_blurFragUB[BlurSubPass_V]));
        builder.AddPass("bloom-vblur", setup);
    }

    // ADD hVBlurOutput -> hSource
    {
        GraphBuilder2::PassSetup setup(builder);
        setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_colourTexture", hVBlurOutput, ShaderType_Frag));
        setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(                 hSource, GraphBuilder::LoadOp_Load, BlendMode_Add));
        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader(GraphBuilder::FragShaderData("CopyPixel.hlsl", nullptr, "COPY_RRR"));
        setup.m_isResult = true;
        builder.AddPass("bloom-add", setup);
    }

    return true;
#else
    return false;
#endif
}

#ifndef GRAPH_BUILDER_DISABLE_LEGACY
// DeviceRenderTargetFormat_DefaultMonoTarget instead? doesn't explicitly specify if it's 8bit/float though
void BloomGraphNode::GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups)
{
    unsigned int width = templateData.m_width / downScale;
    unsigned int height = templateData.m_height / downScale;

    const char* reduceTarget = "reduce";
    const char* hBlurTarget = "hblur";
    const char* vBlurTarget = "vblur";

    {
        GraphBuilder::PassSetup reduce(templateData, "bloom-reduce");
        reduce.AddFragColourPassInput("g_colourTexture", GraphBuilder::PassSetup::AttachmentNameSource);
        reduce.AddColourOutput(reduceTarget, BlendMode_None, GraphBuilder::LoadOp_DontCare, DeviceRenderTargetFormat_ARGB_U8);
        reduce.SetVertShader("CopyVertex.hlsl");
        reduce.SetFragShader("CopyPixel.hlsl");
        reduce.SetSize(width, height);
        passSetups.push_back(reduce);
    }

    {
        GraphBuilder::PassSetup hBlur(templateData, "bloom-hblur");
        hBlur.AddFragColourPassInput("g_colourTexture", reduceTarget);
        hBlur.AddColourOutput(hBlurTarget, BlendMode_None, GraphBuilder::LoadOp_DontCare, DeviceRenderTargetFormat_R_Float);
        hBlur.SetVertShader(GraphBuilder::VertShaderData("BlurVertex.hlsl", &m_blurVertUB[BlurSubPass_H]));
        hBlur.SetFragShader(GraphBuilder::FragShaderData("BlurPixel.hlsl", &m_blurFragUB[BlurSubPass_H]));
        hBlur.SetSize(width, height);
        passSetups.push_back(hBlur);
    }

    {
        GraphBuilder::PassSetup vBlur(templateData, "bloom-vblur");
        vBlur.AddFragColourPassInput("g_colourTexture", hBlurTarget);
        vBlur.AddColourOutput(vBlurTarget, BlendMode_None, GraphBuilder::LoadOp_DontCare, DeviceRenderTargetFormat_R_Float);
        vBlur.SetVertShader(GraphBuilder::VertShaderData("BlurVertex.hlsl", &m_blurVertUB[BlurSubPass_V]));
        vBlur.SetFragShader(GraphBuilder::FragShaderData("BlurPixel.hlsl", &m_blurFragUB[BlurSubPass_V]));
        vBlur.SetSize(width, height);
        passSetups.push_back(vBlur);
    }

    {
        GraphBuilder::PassSetup resolve(templateData, "bloom-add");
        resolve.AddFragColourPassInput("g_colourTexture", vBlurTarget);
        resolve.AddColourOutput(GraphBuilder::PassSetup::AttachmentNameSource, BlendMode_Add, GraphBuilder::LoadOp_Load);
        resolve.SetVertShader("CopyVertex.hlsl");
        resolve.SetFragShader(GraphBuilder::FragShaderData("CopyPixel.hlsl", nullptr, "COPY_RRR"));
        resolve.SetIsResult();
        passSetups.push_back(resolve);
    }
}
#endif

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
