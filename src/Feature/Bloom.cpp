#include "stdafx.h"
#include "Feature/Bloom.h"

#include "Feature/FullScreenEffect.h"
#include "Buffer/ConstantBuffer.h"
#include "Texture/TextureSampler.h"
#include "Texture/Texture.h"
#include "State/BlendState.h"
#include "Device.h"

Bloom::Bloom(Device* device)
    :   m_device(device)
{
    // nb. these could be mono textures
    // probably increasing the bit depth would help too
    m_hOutput = device->CreateRenderTarget(ResourceName("HBlur"), device->GetWidth() / 4, device->GetHeight() / 4, Device::RenderTargetFormat_R_F32);
    m_vOutput = device->CreateRenderTarget(ResourceName("VBlur"), device->GetWidth() / 4, device->GetHeight() / 4, Device::RenderTargetFormat_R_F32);

    std::vector<std::string> defines;
    m_blurEffect = new FullScreenEffect(device, "BlurVertex.hlsl", "BlurPixel.hlsl", defines);

    m_blurVertexConstantBuffer = device->CreateConstantBuffer(ResourceName("BlurVCB"), NULL, sizeof(BlurVertexConstantBuffer), true);
    m_blurPixelConstantBuffer  = device->CreateConstantBuffer(ResourceName("BlurPCB"), NULL, sizeof(BlurPixelConstantBuffer), true);

    TextureSamplerSetup samplerSetup;
    samplerSetup.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
    samplerSetup.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;
    //samplerSetup.m_interpolate = false;
    m_blurTextureSampler = device->CreateTextureSampler(samplerSetup); // TODO: bad sampler? should we have a point sampler instead?

    BlendStateSetup blendSetup;
    blendSetup.AdditiveBlend = true;
    m_addBlend = device->CreateBlendState(ResourceName("BlurAddBlend"), blendSetup);
}

Bloom::~Bloom()
{
    delete m_addBlend;

    delete m_blurTextureSampler;
    delete m_blurVertexConstantBuffer;
    delete m_blurPixelConstantBuffer;

    delete m_blurEffect;

    delete m_hOutput;
    delete m_vOutput;
}

void Bloom::Apply(Texture* buffer)
{
    m_device->PushDebugEvent("Bloom:HBlur");
    Blur(buffer, m_hOutput, 1.0f, 0.0f, 1.0f);
    m_device->PopDebugEvent();

    m_device->PushDebugEvent("Bloom:VBlur");
    Blur(m_hOutput, m_vOutput, 0.0f, 1.0f, 0.35f);
    m_device->PopDebugEvent();

    m_device->PushDebugEvent("Bloom:Add");
    Add(m_vOutput, buffer);
    m_device->PopDebugEvent();
}

void Bloom::Blur(Texture* inBuffer, Texture* outBuffer, float xMul, float yMul, float lumMul)
{
    Texture* mrt[] = { outBuffer };
    m_device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), NULL);

    {
        Device::ConstantBufferMapHelper<BlurVertexConstantBuffer> helper(m_device, m_blurVertexConstantBuffer);
        BlurVertexConstantBuffer* data = helper.GetData();

        data->m_pixelSize.x = (1.0f / (float)outBuffer->GetWidth() ) * xMul;
        data->m_pixelSize.y = (1.0f / (float)outBuffer->GetHeight()) * yMul;
    }
    m_device->SetVertexConstantBuffer(Device::VertexConstantBufferID_PerFrame, m_blurVertexConstantBuffer);

    {
        Device::ConstantBufferMapHelper<BlurPixelConstantBuffer> helper(m_device, m_blurPixelConstantBuffer);
        BlurPixelConstantBuffer* data = helper.GetData();

        data->m_multiplier = lumMul;
    }
    m_device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PerFrame, m_blurPixelConstantBuffer);

    m_device->SetShaderResource(0, inBuffer, m_blurTextureSampler);

    m_blurEffect->Render(m_device);
}

void Bloom::Add(Texture* vBlur, Texture* outBuffer)
{
    Texture* mrt[] = { outBuffer };
    m_device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), NULL);

    m_device->SetShaderResource(0, vBlur, m_blurTextureSampler);

    m_device->PushBlendState(m_addBlend);
    m_device->RenderFullScreenShader(Device::FullScreenShader_CopyRRR);
    m_device->PopBlendState();
}
