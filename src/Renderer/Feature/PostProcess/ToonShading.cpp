// copy of Toon.h
#include "stdafx.h"
#include "Renderer/Feature/PostProcess/ToonShading.h"
#include "Renderer/Feature/FullScreenEffect.h"
#include "RenderAPI/Core/DebugUtil/Text.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Base/Texture/TextureSampler.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Base/Buffer/ConstantBuffer.h"

ToonShading::ToonShading(Device* device, Texture* diffuse)
    : m_diffuse(diffuse)
{
    std::vector<std::string> defines;
    m_effect = new FullScreenEffect(device, "GenericUVVertex.hlsl", "ToonShadingPixel.hlsl", defines);

    m_ToonConstantBuffer = device->CreateConstantBuffer(ResourceName("ToonCB"), NULL, sizeof(ToonConstantBuffer), true);

    TextureSamplerSetup samplerSetup;
    samplerSetup.m_interpolate = false;
    samplerSetup.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
    samplerSetup.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;
    m_ToonTextureSampler = device->CreateTextureSampler(samplerSetup, 1);

    m_cbCopy.m_pixelSize.x = 1.0f / (float)device->GetWidth();
    m_cbCopy.m_pixelSize.y = 1.0f / (float)device->GetHeight();

    TextureSetup toonLumSetup;
    toonLumSetup.Init("ToonLum.bmp");
    toonLumSetup.m_forceLinear = true;
    m_toonLumTexture = TextureManager::Load(toonLumSetup);

    RebuildPixelConstantBuffer();
}

ToonShading::~ToonShading()
{
    TextureManager::Free(m_toonLumTexture);

    delete m_ToonTextureSampler;
    delete m_ToonConstantBuffer;

    delete m_effect;
}

void ToonShading::Render(Device* device, Texture* source, Texture* target)
{
    ScopedDebugEvent marker(device, "ToonShading");

    // set targets
    Texture* mrt[] = { target };
    device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), NULL);

    // set sources
    device->SetPixelShaderResource(0, source, m_ToonTextureSampler);
    device->SetPixelShaderResource(1, m_diffuse, m_ToonTextureSampler);
    device->SetPixelShaderResource(9, m_toonLumTexture, m_ToonTextureSampler);

    // update constant buffer from our cache
    device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PostProcess, m_ToonConstantBuffer);

    //
    m_effect->Render(device);
}

void ToonShading::RebuildPixelConstantBuffer()
{
    Device* device = Device::Get();

    ToonConstantBuffer* cb = (ToonConstantBuffer*)device->Map(m_ToonConstantBuffer);
    memcpy(cb, &m_cbCopy, sizeof(m_cbCopy));
    device->Unmap(m_ToonConstantBuffer);
    device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PostProcess, m_ToonConstantBuffer);
}
