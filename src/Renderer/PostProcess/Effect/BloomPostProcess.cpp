#include "stdafx.h"
#include "Renderer/PostProcess/Effect/BloomPostProcess.h"

BloomPostProcess::BloomPostProcess()
    : PostProcess("Bloom")
{
    for (size_t pass = 0; pass < num_BlurPass; ++pass)
    {
        m_blurVertUB[pass].Init("cbEffect", &m_blurVertCB[pass], sizeof(m_blurVertCB[pass]));
        m_blurFragUB[pass].Init("cbEffect", &m_blurFragCB[pass], sizeof(m_blurFragCB[pass]));
    }

    RegisterRangedFloat("PostProc.Bloom.Value", m_blurFragCB[BlurPass_V].m_multiplier, 0, 2);
}

// DeviceRenderTargetFormat_DefaultMonoTarget instead? doesn't explicitly specify if it's 8bit/float though
void BloomPostProcess::GatherPassSetups(const TemplateData& templateData, std::vector<PassSetup>& passSetups)
{
    unsigned int width = templateData.m_width / downScale;
    unsigned int height = templateData.m_height / downScale;

    const char* reduceTarget = "reduce";
    const char* hBlurTarget = "hblur";
    const char* vBlurTarget = "vblur";

    {
        PassSetup reduce(templateData, "reduce");
        reduce.AddFragColourPassInput("g_colourTexture", PassSetup::AttachmentNameSource);
        reduce.AddColourOutput(reduceTarget, BlendMode_None, DeviceRenderTargetFormat_ARGB_U8);
        reduce.SetVertShader("CopyVertex.hlsl");
        reduce.SetFragShader("CopyPixel.hlsl");
        reduce.SetSize(width, height);
        passSetups.push_back(reduce);
    }

    {
        PassSetup hBlur(templateData, "hblur");
        hBlur.AddFragColourPassInput("g_colourTexture", reduceTarget);
        hBlur.AddColourOutput(hBlurTarget, BlendMode_None, DeviceRenderTargetFormat_R_Float);
        hBlur.SetVertShader(ShaderData("BlurVertex.hlsl", &m_blurVertUB[BlurPass_H]));
        hBlur.SetFragShader(ShaderData("BlurPixel.hlsl", &m_blurFragUB[BlurPass_H]));
        hBlur.SetSize(width, height);
        passSetups.push_back(hBlur);
    }

    {
        PassSetup vBlur(templateData, "vblur");
        vBlur.AddFragColourPassInput("g_colourTexture", hBlurTarget);
        vBlur.AddColourOutput(vBlurTarget, BlendMode_None, DeviceRenderTargetFormat_R_Float);
        vBlur.SetVertShader(ShaderData("BlurVertex.hlsl", &m_blurVertUB[BlurPass_V]));
        vBlur.SetFragShader(ShaderData("BlurPixel.hlsl", &m_blurFragUB[BlurPass_V]));
        vBlur.SetSize(width, height);
        passSetups.push_back(vBlur);
    }

    {
        PassSetup resolve(templateData, "add");
        resolve.AddFragColourPassInput("g_colourTexture", vBlurTarget);
        resolve.AddColourOutput(PassSetup::AttachmentNameSource, BlendMode_Add);
        resolve.SetVertShader("CopyVertex.hlsl");
        resolve.SetFragShader(ShaderData("CopyPixel.hlsl", nullptr, "COPY_RRR"));
        resolve.SetIsResult();
        passSetups.push_back(resolve);
    }
}

void BloomPostProcess::Update(const TemplateData& templateData)
{
    unsigned int width = templateData.m_width / downScale;
    unsigned int height = templateData.m_height / downScale;

    // this uses output width (per original shader), you'd think it should use input width?
    m_blurVertCB[BlurPass_H].m_pixelSize.x = 1.0f * (1.0f / width);
    m_blurVertCB[BlurPass_H].m_pixelSize.y = 0.0f * (1.0f / height);
    m_blurFragCB[BlurPass_H].m_multiplier = 1.0f;
    m_blurFragCB[BlurPass_H].m_mask = DirectX::XMFLOAT3(1, 1, 1);

    m_blurVertCB[BlurPass_V].m_pixelSize.x = 0.0f * (1.0f / width);
    m_blurVertCB[BlurPass_V].m_pixelSize.y = 1.0f * (1.0f / height);
    m_blurFragCB[BlurPass_V].m_multiplier = 0.35f;
    m_blurFragCB[BlurPass_V].m_mask = DirectX::XMFLOAT3(1, 1, 1);//DirectX::XMFLOAT3(1, 0, 0);

    // TODO: probably caller should call us once when it gathers samples to
    for (size_t pass = 0; pass < num_BlurPass; ++pass)
    {
        m_blurVertUB[pass].m_dirty = true;
        m_blurFragUB[pass].m_dirty = true;
    }
}
