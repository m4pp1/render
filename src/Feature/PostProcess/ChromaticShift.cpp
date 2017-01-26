#include "stdafx.h"
#include "Feature/PostProcess/ChromaticShift.h"

#include "Feature/FullScreenEffect.h"
#include "Texture/TextureSampler.h"
#include "Texture/TextureManager.h"
#include "Texture/Texture.h"
#include "Buffer/ConstantBuffer.h"
#include "DebugUtil/Text.h"
#include "Device.h"
#include "FileSystem.h"

//#define TEST_IMAGE

ChromaticShift::ChromaticShift(Device* device)
    :   m_amount(1.0f)
    ,   m_amount2(1.0f)
{
    std::vector<std::string> defines;
    m_effect = new FullScreenEffect(device, "ChromaticShiftVertex.hlsl", "ChromaticShiftPixel.hlsl", defines);

    VertexConstantBufferData cb;
    cb.m_pixelSize.x = 1.0f / (float)device->GetWidth();
    cb.m_pixelSize.y = 1.0f / (float)device->GetHeight();

    m_vertexConstantBuffer = device->CreateConstantBuffer(ResourceName("CSVCB"), &cb, sizeof(VertexConstantBufferData), false);
    m_pixelConstantBuffer  = device->CreateConstantBuffer(ResourceName("CSPCB"), NULL, sizeof(PixelConstantBufferData), true);

    TextureSamplerSetup samplerSetup;
    samplerSetup.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
    samplerSetup.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;
    m_textureSampler = device->CreateTextureSampler(samplerSetup); // TODO: bad sampler? should we have a point sampler instead?

#ifdef TEST_IMAGE
    m_testImage = TextureManager::Load("grid.gif", false);
#endif

    RegisterRangedFloat("Toon.shiftR", m_amount, 0, 2);
    RegisterRangedFloat("Toon.shiftB", m_amount2, 0, 2);
}

ChromaticShift::~ChromaticShift()
{
#ifdef TEST_IMAGE
    TextureManager::Free(m_testImage);
#endif

    delete m_effect;
    delete m_vertexConstantBuffer;
    delete m_pixelConstantBuffer;
}

void ChromaticShift::Render(Device* device, Texture* in, Texture* out)
{
    if (GetAsyncKeyState('5') == 0)
    {
        /*
        // logic
        float delta = 0.01f;
        if (GetAsyncKeyState('1'))
            m_amount -= delta;
        if (GetAsyncKeyState('2'))
            m_amount += delta;

        if (GetAsyncKeyState('3'))
            m_amount2 -= delta;
        if (GetAsyncKeyState('4'))
            m_amount2 += delta;

        char buf[64];
        sprintf_s(buf, "amount: %.02f, %.02f", m_amount, m_amount2);
        Text::Render2D(buf, DirectX::XMLoadFloat2(&DirectX::XMFLOAT2(0.0f, 0.9f)), DirectX::XMFLOAT4(0, 0, 0, 1));
        */

        // buffers
        PixelConstantBufferData* data = (PixelConstantBufferData*)device->Map(m_pixelConstantBuffer);
        data->m_bulge.x = m_amount;
        data->m_bulge.y = m_amount2;
        device->Unmap(m_pixelConstantBuffer);

        device->SetVertexConstantBuffer(Device::VertexConstantBufferID_PostProcess, m_vertexConstantBuffer);
        device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PostProcess, m_pixelConstantBuffer);

        // outputs
        Texture* mrt[] = { out };
        device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), NULL);

        // inputs
        #ifdef TEST_IMAGE
        device->SetShaderResource(0, m_testImage, m_textureSampler);
        #else
        device->SetShaderResource(0, in, m_textureSampler);
        #endif

        //
        m_effect->Render(device);
    }
    else
    {
        device->CopyTexture(in, out);
    }
}
