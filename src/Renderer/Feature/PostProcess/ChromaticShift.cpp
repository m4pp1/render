#include "stdafx.h"
#include "Renderer/Feature/PostProcess/ChromaticShift.h"

#include "Renderer/Feature/FullScreenEffect.h"
#include "RenderAPI/Base/Texture/TextureSampler.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Core/DebugUtil/Text.h"
#include "RenderAPI/Base/Buffer/ConstantBuffer.h"
#include "RenderAPI/Device.h"

//#define TEST_IMAGE

ChromaticShift::ChromaticShift(Device* device)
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
    m_textureSampler = device->CreateTextureSampler(samplerSetup, 1); // TODO: bad sampler? should we have a point sampler instead?

#ifdef TEST_IMAGE
    m_testImage = TextureManager::Load("grid.gif", false);
#endif

    m_cbCopy.m_bulge.x = 1.0f;
    m_cbCopy.m_bulge.y = 1.0f;

    RebuildPixelConstantBuffer();

    RegisterRangedFloat("PostProc.ChromaticShift.R", m_cbCopy.m_bulge.x, 0, 2);
    RegisterRangedFloat("PostProc.ChromaticShift.B", m_cbCopy.m_bulge.y, 0, 2);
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
        // buffers
        device->SetVertexConstantBuffer(Device::VertexConstantBufferID_PostProcess, m_vertexConstantBuffer);
        device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PostProcess, m_pixelConstantBuffer);

        // outputs
        Texture* mrt[] = { out };
        device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), NULL);

        // inputs
        #ifdef TEST_IMAGE
        device->SetPixelShaderResource(0, m_testImage, m_textureSampler);
        #else
        device->SetPixelShaderResource(0, in, m_textureSampler);
        #endif

        //
        m_effect->Render(device);
    }
    else
    {
        device->CopyTexture(in, out);
    }
}

void ChromaticShift::RebuildPixelConstantBuffer()
{
    Device* device = Device::Get();

    PixelConstantBufferData* data = (PixelConstantBufferData*)device->Map(m_pixelConstantBuffer);
    memcpy(data, &m_cbCopy, sizeof(m_cbCopy));
    device->Unmap(m_pixelConstantBuffer);
}
