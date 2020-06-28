#include "stdafx.h"
#include "Renderer/Pass/Effects/BloomPass.h"

BloomPass::BloomPass()
    : Pass("Bloom")
{
    for (size_t subPass = 0; subPass < num_BlurSubPass; ++subPass)
    {
        m_blurVertUB[subPass].Init("cbEffect", &m_blurVertCB[subPass], sizeof(m_blurVertCB[subPass]));
        m_blurFragUB[subPass].Init("cbEffect", &m_blurFragCB[subPass], sizeof(m_blurFragCB[subPass]));
    }

    RegisterRangedFloat("PostProc.Bloom.Value", m_blurFragCB[BlurSubPass_V].m_multiplier, 0, 2);
}

// DeviceRenderTargetFormat_DefaultMonoTarget instead? doesn't explicitly specify if it's 8bit/float though
void BloomPass::GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups)
{
    unsigned int width = templateData.m_width / downScale;
    unsigned int height = templateData.m_height / downScale;

    const char* reduceTarget = "reduce";
    const char* hBlurTarget = "hblur";
    const char* vBlurTarget = "vblur";

    {
        SubPassSetup reduce(templateData, "bloom-reduce");
        reduce.AddFragColourPassInput("g_colourTexture", SubPassSetup::AttachmentNameSource);
        reduce.AddColourOutput(reduceTarget, BlendMode_None, LoadOp_DontCare, DeviceRenderTargetFormat_ARGB_U8);
        reduce.SetVertShader("CopyVertex.hlsl");
        reduce.SetFragShader("CopyPixel.hlsl");
        reduce.SetSize(width, height);
        subPassSetups.push_back(reduce);
    }

    {
        SubPassSetup hBlur(templateData, "bloom-hblur");
        hBlur.AddFragColourPassInput("g_colourTexture", reduceTarget);
        hBlur.AddColourOutput(hBlurTarget, BlendMode_None, LoadOp_DontCare, DeviceRenderTargetFormat_R_Float);
        hBlur.SetVertShader(VertShaderData("BlurVertex.hlsl", &m_blurVertUB[BlurSubPass_H]));
        hBlur.SetFragShader(FragShaderData("BlurPixel.hlsl", &m_blurFragUB[BlurSubPass_H]));
        hBlur.SetSize(width, height);
        subPassSetups.push_back(hBlur);
    }

    {
        SubPassSetup vBlur(templateData, "bloom-vblur");
        vBlur.AddFragColourPassInput("g_colourTexture", hBlurTarget);
        vBlur.AddColourOutput(vBlurTarget, BlendMode_None, LoadOp_DontCare, DeviceRenderTargetFormat_R_Float);
        vBlur.SetVertShader(VertShaderData("BlurVertex.hlsl", &m_blurVertUB[BlurSubPass_V]));
        vBlur.SetFragShader(FragShaderData("BlurPixel.hlsl", &m_blurFragUB[BlurSubPass_V]));
        vBlur.SetSize(width, height);
        subPassSetups.push_back(vBlur);
    }

    {
        SubPassSetup resolve(templateData, "bloom-add");
        resolve.AddFragColourPassInput("g_colourTexture", vBlurTarget);
        resolve.AddColourOutput(SubPassSetup::AttachmentNameSource, BlendMode_Add, LoadOp_Load);
        resolve.SetVertShader("CopyVertex.hlsl");
        resolve.SetFragShader(FragShaderData("CopyPixel.hlsl", nullptr, "COPY_RRR"));
        resolve.SetIsResult();
        subPassSetups.push_back(resolve);
    }
}

void BloomPass::Update(const TemplateData& templateData, std::vector<AdditionalTransition>& additionalTransitions)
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
