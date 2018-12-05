// copy of Toon.h
#include "stdafx.h"
#include "Renderer/Feature/PostProcess/ToonOutline.h"
#include "Renderer/Feature/PostProcess/ToonShading.h"

#include "RenderAPI/Base/Buffer/ConstantBuffer.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Base/Texture/TextureSampler.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Core/DebugUtil/Text.h"
#include "RenderAPI/Device.h"
#include "Renderer/Feature/FullScreenEffect.h"

ToonOutline::ToonOutline(Device* device, ToonShading* toonShading, Texture* normals, Texture* depthStencil)
    : m_toonShading(toonShading)
    , m_normals(normals)
    , m_depthStencil(depthStencil)
{
    std::vector<std::string> defines;
    m_effect = new FullScreenEffect(device, "GenericUVVertex.hlsl", "ToonOutlinePixel.hlsl", defines);

    m_ToonConstantBuffer = device->CreateConstantBuffer(ResourceName("ToonCB"), NULL, sizeof(ToonConstantBuffer), true);

    TextureSamplerSetup samplerSetup;
    samplerSetup.m_interpolate = false;
    samplerSetup.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
    samplerSetup.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;
    m_ToonTextureSampler = device->CreateTextureSampler(samplerSetup, 1);

    m_cbCopy.m_pixelSize.x = 1.0f / (float)device->GetWidth();
    m_cbCopy.m_pixelSize.y = 1.0f / (float)device->GetHeight();
    m_cbCopy.m_normalMult = 0.35f;
    m_cbCopy.m_depthMult = 0.15f;
    m_cbCopy.m_outlineThreshold = 0.8f;

    RebuildPixelConstantBuffer();

    RegisterRangedFloat("PostProc.Toon.normalMult", m_cbCopy.m_normalMult, 0, 5);
    RegisterRangedFloat("PostProc.Toon.depthMult", m_cbCopy.m_depthMult, 0, 1);
    RegisterRangedFloat("PostProc.Toon.outlineThreshold", m_cbCopy.m_outlineThreshold, 0, 1);
}

ToonOutline::~ToonOutline()
{
    delete m_ToonTextureSampler;
    delete m_ToonConstantBuffer;

    delete m_effect;
}

bool ToonOutline::ShouldBeRendered(Device* device) const
{
    return m_toonShading->ShouldBeRendered(device);
}

void ToonOutline::Render(Device* device, Texture* source, Texture* target)
{
    ScopedDebugEvent marker(device, "ToonOutline");

    // set targets
    Texture* mrt[] = { target };
    device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), NULL);

    // set sources
    device->SetPixelShaderResource(0, source, m_ToonTextureSampler);
    device->SetPixelShaderResource(1, m_normals, m_ToonTextureSampler);
    device->SetPixelShaderResource(2, m_depthStencil, m_ToonTextureSampler);

    // update constant buffer from our cache
    device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PostProcess, m_ToonConstantBuffer);

    //
    m_effect->Render(device);
}

void ToonOutline::RebuildPixelConstantBuffer()
{
    Device* device = Device::Get();

    ToonConstantBuffer* cb = (ToonConstantBuffer*)device->Map(m_ToonConstantBuffer);
    memcpy(cb, &m_cbCopy, sizeof(m_cbCopy));
    device->Unmap(m_ToonConstantBuffer);
    device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PostProcess, m_ToonConstantBuffer);
}
