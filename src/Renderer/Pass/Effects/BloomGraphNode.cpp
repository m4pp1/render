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
