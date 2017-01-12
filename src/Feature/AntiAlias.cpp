#include "stdafx.h"
#include "Feature/AntiAlias.h"

#include "Device.h"
#include "Feature/FullScreenEffect.h"
#include "Buffer/ConstantBuffer.h"
#include "Texture/TextureSampler.h"
#include "Texture/Texture.h"

AntiAlias::AntiAlias(Device* device)
    :   m_device(device)
    ,   m_enabled(true)
{
    m_targetLighting = device->CreateRenderTarget(ResourceName("LightingTarget"), device->GetWidth(), device->GetHeight(), Device::RenderTargetFormat_BackBufferCompatible);

    std::vector<std::string> defines;
    m_effect = new FullScreenEffect(device, "AntiAliasVertex.hlsl", "AntiAliasPixel.hlsl", defines);

    AntiAliasConstantBuffer cb;
    cb.m_pixelSize.x = 1.0f / (float)device->GetWidth();
    cb.m_pixelSize.y = 1.0f / (float)device->GetHeight();

    m_antiAliasConstantBuffer = device->CreateConstantBuffer(ResourceName("AACB"), &cb, sizeof(AntiAliasConstantBuffer), false);

    TextureSamplerSetup samplerSetup;
    m_antiAliasTextureSampler = device->CreateTextureSampler(samplerSetup); // TODO: bad sampler? should we have a point sampler instead?
}

AntiAlias::~AntiAlias()
{
    delete m_antiAliasTextureSampler;
    delete m_antiAliasConstantBuffer;

    delete m_effect;

    delete m_targetLighting;
}

void AntiAlias::ApplyAntiAliasToBackBuffer(Texture* backBuffer, Texture* deferredNormal)
{
    ScopedDebugEvent marker(m_device, "AntiAlias");

    m_enabled = (GetAsyncKeyState(VK_CONTROL) == 0);

    if (m_enabled)
    {
        // target: back buffer
        Texture* mrt[] = { backBuffer };
        m_device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), NULL);

        //
        m_device->SetShaderResource(0, deferredNormal, m_antiAliasTextureSampler);
        m_device->SetShaderResource(1, m_targetLighting, m_antiAliasTextureSampler);

        //
        m_device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PerFrame, m_antiAliasConstantBuffer);

        //
        m_effect->Render(m_device);
    }
    else
    {
        // simple copy
        m_device->CopyTexture(m_targetLighting, backBuffer);
    }
}
