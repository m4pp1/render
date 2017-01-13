#include "stdafx.h"
#include "Feature/ChromaticShift.h"

#include "Feature/FullScreenEffect.h"
#include "Texture/TextureSampler.h"
#include "Device.h"

ChromaticShift::ChromaticShift(Device* device)
{
    std::vector<std::string> defines;
    m_effect = new FullScreenEffect(device, "ChromaticShiftVertex.hlsl", "ChromaticShiftPixel.hlsl", defines);

    ConstantBufferData cb;
    cb.m_pixelSize.x = 1.0f / (float)device->GetWidth();
    cb.m_pixelSize.y = 1.0f / (float)device->GetHeight();

    m_constantBuffer = device->CreateConstantBuffer(ResourceName("CSCB"), &cb, sizeof(ConstantBufferData), false);

    TextureSamplerSetup samplerSetup;
    m_textureSampler = device->CreateTextureSampler(samplerSetup); // TODO: bad sampler? should we have a point sampler instead?
}

ChromaticShift::~ChromaticShift()
{
    delete m_effect;
}

void ChromaticShift::Render(Device* device, Texture* in, Texture* out)
{
    bool enabled = (GetAsyncKeyState('1') != 0);

    if (enabled)
    {
        Texture* mrt[] = { out };
        device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), NULL);

        device->SetShaderResource(0, in, m_textureSampler);
        device->SetVertexConstantBuffer(Device::VertexConstantBufferID_PostProcess, m_constantBuffer);

        m_effect->Render(device);
    }
    else
    {
        device->CopyTexture(in, out);
    }
}
