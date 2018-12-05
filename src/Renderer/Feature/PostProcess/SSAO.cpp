// see comments in SSAOPixel.hlsl

#include "stdafx.h"
#include "Renderer/Feature/PostProcess/SSAO.h"

#include "Renderer/Feature/FullScreenEffect.h"
#include "RenderAPI/Base/Buffer/ConstantBuffer.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Base/Texture/TextureSampler.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Device.h"

// used for debugging GetPosition() in SSAOPixel.hlsl
//#define DEBUG_OUTPUT_POS_TEXTURE

SSAO::SSAO(Device* device, Texture* depthTexture, Texture* normalTexture)
    : m_depthTexture(depthTexture)
    , m_normalTexture(normalTexture)
{
    std::vector<std::string> defines;
    #ifdef DEBUG_OUTPUT_POS_TEXTURE
    defines.push_back("DEBUG_OUTPUT_POS_TEXTURE");
    #endif
    m_effect = new FullScreenEffect(device, "DeferredLightingVertex.hlsl", "SSAOPixel.hlsl", defines);

    m_pixelConstantBuffer = device->CreateConstantBuffer(ResourceName("SSAOPCB"), NULL, sizeof(SSAOPixelConstantBuffer), true);

    TextureSamplerSetup samplerSetup;
    m_randomSampler = device->CreateTextureSampler(samplerSetup, 1);

    samplerSetup.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
    samplerSetup.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;
    samplerSetup.m_interpolate = false; // depth could possibly be interpolated, but we can't sensibly interpolate normals (as they're signed)
    m_textureSampler = device->CreateTextureSampler(samplerSetup, 1);

    samplerSetup.m_interpolate = true;
    m_depthSampler = device->CreateTextureSampler(samplerSetup, 1);

    TextureSetup randomNormalSetup;
    randomNormalSetup.Init("RandomNormal.jpg");
    randomNormalSetup.m_forceLinear = true;
    m_randomNormalTexture = TextureManager::Load(randomNormalSetup);

    m_cbCopy.g_screenSize.x = (float)device->GetWidth();
    m_cbCopy.g_screenSize.y = (float)device->GetHeight();
    m_cbCopy.g_randomTextureSize.x = (float)m_randomNormalTexture->GetWidth();
    m_cbCopy.g_randomTextureSize.y = (float)m_randomNormalTexture->GetHeight();
    m_cbCopy.g_scale = 1.0f;
    m_cbCopy.g_bias = 0.73f;//0.01f;
    m_cbCopy.g_sampleRadius = 2.0f;//0.05f; (this is already divided by z, so it probably doesn't need to be so small)
    m_cbCopy.g_intensity = 0.32f;

    RegisterRangedFloat("PostProc.SSAO.sampleRadius (radius around the point to sample, will be divided by z)", m_cbCopy.g_sampleRadius, 0.01f, 2);
    RegisterRangedFloat("PostProc.SSAO.bias (higher values reduce use of normal)", m_cbCopy.g_bias, 0, 1);
    RegisterRangedFloat("PostProc.SSAO.scale (higher values reduce use of distance)", m_cbCopy.g_scale, 0, 1);
    RegisterRangedFloat("PostProc.SSAO.intensity (final multiplier)", m_cbCopy.g_intensity, 0, 1);

    RebuildPixelConstantBuffer();

    #ifdef DEBUG_OUTPUT_POS_TEXTURE
    m_testTexture = device->CreateRenderTarget(ResourceName("OutPosition"), device->GetWidth(), device->GetHeight(), DeviceRenderTargetFormat_ARGB_Float);
    #endif
}

SSAO::~SSAO()
{
    #ifdef DEBUG_OUTPUT_POS_TEXTURE
    delete m_testTexture;
    #endif

    TextureManager::Free(m_randomNormalTexture);

    delete m_depthSampler;
    delete m_textureSampler;
    delete m_randomSampler;

    delete m_pixelConstantBuffer;
    delete m_effect;
}

void SSAO::RebuildPixelConstantBuffer()
{
    Device* device = Device::Get();

    SSAOPixelConstantBuffer* data = (SSAOPixelConstantBuffer*)device->Map(m_pixelConstantBuffer);
    memcpy(data, &m_cbCopy, sizeof(m_cbCopy));
    device->Unmap(m_pixelConstantBuffer);
}

void SSAO::Render(Device* device, Texture* source, Texture* target)
{
    ScopedDebugEvent marker(device, "SSAO");

    Texture* mrt[] = 
    { 
        target, 
        #ifdef DEBUG_OUTPUT_POS_TEXTURE
        m_testTexture
        #endif
    };
    device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), NULL);

    device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PostProcess, m_pixelConstantBuffer);

    device->SetPixelShaderResource(0, source, m_textureSampler);
    device->SetPixelShaderResource(1, m_randomNormalTexture, m_randomSampler);
    device->SetPixelShaderResource(2, m_depthTexture, m_depthSampler);
    device->SetPixelShaderResource(3, m_normalTexture, m_textureSampler);

    m_effect->Render(device);
}
