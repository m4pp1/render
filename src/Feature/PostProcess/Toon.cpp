// copy of Toon.h
#include "stdafx.h"
#include "Feature/PostProcess/Toon.h"

#include "Device.h"
#include "Feature/FullScreenEffect.h"
#include "Buffer/ConstantBuffer.h"
#include "Texture/TextureManager.h"
#include "Texture/TextureSampler.h"
#include "Texture/Texture.h"
#include "DebugUtil/Text.h"

Toon::Toon(Device* device, Texture* diffuse, Texture* normals, Texture* depthStencil)
    : m_enabled(true)
    , m_diffuse(diffuse)
    , m_normals(normals)
    , m_depthStencil(depthStencil)
{
    std::vector<std::string> defines;
    m_effect = new FullScreenEffect(device, "GenericUVVertex.hlsl", "ToonPixel.hlsl", defines);

    m_ToonConstantBuffer = device->CreateConstantBuffer(ResourceName("ToonCB"), NULL, sizeof(ToonConstantBuffer), true);

    TextureSamplerSetup samplerSetup;
    samplerSetup.m_interpolate = false;
    samplerSetup.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
    samplerSetup.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;
    m_ToonTextureSampler = device->CreateTextureSampler(samplerSetup);

    m_cbCopy.m_pixelSize.x = 1.0f / (float)device->GetWidth();
    m_cbCopy.m_pixelSize.y = 1.0f / (float)device->GetHeight();
    m_cbCopy.m_normalMult = 0.35f;
    m_cbCopy.m_depthMult = 0.15f;
    m_cbCopy.m_outlineThreshold = 0.8f;

    m_toonLumTexture = TextureManager::Load("ToonLum.bmp", false, true);

    RebuildPixelConstantBuffer();

    RegisterRangedFloat("PostProc.Toon.normalMult", m_cbCopy.m_normalMult, 0, 5);
    RegisterRangedFloat("PostProc.Toon.depthMult", m_cbCopy.m_depthMult, 0, 1);
    RegisterRangedFloat("PostProc.Toon.outlineThreshold", m_cbCopy.m_outlineThreshold, 0, 1);
}

Toon::~Toon()
{
    TextureManager::Free(m_toonLumTexture);

    delete m_ToonTextureSampler;
    delete m_ToonConstantBuffer;

    delete m_effect;
}

void Scroll(char down, char up, float& num, float delta)
{
    if (GetAsyncKeyState(down))
        num -= delta;
    if (GetAsyncKeyState(up))
        num += delta;
}

void Toon::Render(Device* device, Texture* source, Texture* target)
{
    ScopedDebugEvent marker(device, "Toon");

    /*
    float delta = 0.01f;
    Scroll('1', '2', m_cbCopy.m_normalMult, delta);
    Scroll('3', '4', m_cbCopy.m_depthMult, delta);
    Scroll('5', '6', m_cbCopy.m_outlineThreshold, delta);

    char buf[64];
    sprintf_s(buf, "TOON: normalX: %.02f depthX: %.02f, threshold: %.02f", m_cbCopy.m_normalMult, m_cbCopy.m_depthMult, m_cbCopy.m_outlineThreshold);
    Text::Render2D(buf, DirectX::XMLoadFloat2(&DirectX::XMFLOAT2(-1.0f, 0.9f)), DirectX::XMFLOAT4(1, 1, 1, 1));
    */

    m_enabled = (GetAsyncKeyState(VK_CONTROL) == 0);

    if (m_enabled)
    {
        // set targets
        Texture* mrt[] = { target };
        device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), NULL);

        // set sources
        device->SetPixelShaderResource(0, source, m_ToonTextureSampler);
        device->SetPixelShaderResource(1, m_diffuse, m_ToonTextureSampler);
        device->SetPixelShaderResource(2, m_normals, m_ToonTextureSampler);
        device->SetPixelShaderResource(3, m_depthStencil, m_ToonTextureSampler);
        device->SetPixelShaderResource(4, m_toonLumTexture, m_ToonTextureSampler);

        // update constant buffer from our cache
        device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PostProcess, m_ToonConstantBuffer);

        //
        m_effect->Render(device);
    }
    else
    {
        // simple copy
        device->CopyTexture(source, target);
    }
}

void Toon::RebuildPixelConstantBuffer()
{
    Device* device = Device::Get();

    ToonConstantBuffer* cb = (ToonConstantBuffer*)device->Map(m_ToonConstantBuffer);
    memcpy(cb, &m_cbCopy, sizeof(m_cbCopy));
    device->Unmap(m_ToonConstantBuffer);
    device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PostProcess, m_ToonConstantBuffer);
}
