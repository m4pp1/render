#include "stdafx.h"
#include "Renderer/Feature/PostProcess/AntiAlias.h"
#include "Renderer/Feature/FullScreenEffect.h"
#include "RenderAPI/Base/Texture/TextureSampler.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Base/Buffer/ConstantBuffer.h"

// tbh 'tweakPrefix' is a bit of a bodge, it seems be preferable if we could separate the TweakClass from the implementation
AntiAlias::AntiAlias(Device* device, Texture* normals, const char* tweakPrefix)
    :   m_offsetScale(0.55f)
    ,   m_extraBlur(0.1f)
    ,   m_normals(normals)
{
    std::vector<std::string> defines;
    m_effect = new FullScreenEffect(device, "GenericUVVertex.hlsl", "AntiAliasPixel.hlsl", defines);

    m_antiAliasConstantBuffer = device->CreateConstantBuffer(ResourceName("AACB"), NULL, sizeof(AntiAliasConstantBuffer), true);
    RebuildPixelConstantBuffer();

    TextureSamplerSetup samplerSetup;
    m_antiAliasTextureSampler = device->CreateTextureSampler(samplerSetup, 1); // TODO: bad sampler? should we have a point sampler instead?

    RegisterRangedFloat( (std::string(tweakPrefix) + ".AntiAlias.offsetScale").c_str(), m_offsetScale, 0.01f, 1.0f);
    RegisterRangedFloat( (std::string(tweakPrefix) + ".AntiAlias.extraBlur").c_str(), m_extraBlur, 0.0f, 2.0f);
}

AntiAlias::~AntiAlias()
{
    delete m_antiAliasTextureSampler;
    delete m_antiAliasConstantBuffer;

    delete m_effect;
}

void AntiAlias::RebuildPixelConstantBuffer()
{
    Device* device = Device::Get();

    AntiAliasConstantBuffer* data = (AntiAliasConstantBuffer*)device->Map(m_antiAliasConstantBuffer);

    data->m_pixelSize.x = 1.0f / (float)device->GetWidth() * m_offsetScale;
    data->m_pixelSize.y = 1.0f / (float)device->GetHeight() * m_offsetScale;
    data->m_extraBlur = m_extraBlur;

    device->Unmap(m_antiAliasConstantBuffer);
}

void AntiAlias::Render(Device* device, Texture* source, Texture* target)
{
    ScopedDebugEvent marker(device, "AntiAlias");

    // target: back buffer
    Texture* mrt[] = { target };
    device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), NULL);

    //
    device->SetPixelShaderResource(0, m_normals, m_antiAliasTextureSampler);
    device->SetPixelShaderResource(1, source, m_antiAliasTextureSampler);

    //
    device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PostProcess, m_antiAliasConstantBuffer);

    //
    m_effect->Render(device);
}
