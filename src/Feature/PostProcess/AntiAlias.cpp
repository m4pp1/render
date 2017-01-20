#include "stdafx.h"
#include "Feature/PostProcess/AntiAlias.h"

#include "Device.h"
#include "Feature/FullScreenEffect.h"
#include "Buffer/ConstantBuffer.h"
#include "Texture/TextureSampler.h"
#include "Texture/Texture.h"

AntiAlias::AntiAlias(Device* device, Texture* normals)
    :   m_enabled(true)
    ,   m_normals(normals)
{
    std::vector<std::string> defines;
    m_effect = new FullScreenEffect(device, "GenericUVVertex.hlsl", "AntiAliasPixel.hlsl", defines);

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
}

void AntiAlias::Render(Device* device, Texture* source, Texture* target)
{
    ScopedDebugEvent marker(device, "AntiAlias");

    m_enabled = (GetAsyncKeyState(VK_CONTROL) == 0);

    if (m_enabled)
    {
        // target: back buffer
        Texture* mrt[] = { target };
        device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), NULL);

        //
        device->SetShaderResource(0, m_normals, m_antiAliasTextureSampler);
        device->SetShaderResource(1, source, m_antiAliasTextureSampler);

        //
        device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PostProcess, m_antiAliasConstantBuffer);

        //
        m_effect->Render(device);
    }
    else
    {
        // simple copy
        device->CopyTexture(source, target);
    }
}
