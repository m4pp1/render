#include "stdafx.h"
#include "Renderer/Feature/PostProcess/Bloom.h"
#include "Renderer/Feature/FullScreenEffect.h"
#include "RenderAPI/Base/Texture/TextureSampler.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/Buffer/ConstantBuffer.h"
#include "RenderAPI/Base/State/BlendState.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Device.h"

Bloom::Bloom(Device* device)
    : m_value(0.35f)
{
    m_hOutput = device->CreateRenderTarget(ResourceName("HBlur"), device->GetWidth() / 4, device->GetHeight() / 4, 1, DeviceRenderTargetFormat_R_Float);
    m_vOutput = device->CreateRenderTarget(ResourceName("VBlur"), device->GetWidth() / 4, device->GetHeight() / 4, 1, DeviceRenderTargetFormat_R_Float);

    std::vector<std::string> defines;
    m_blurEffect = new FullScreenEffect(device, "BlurVertex.hlsl", "BlurPixel.hlsl", defines);

    m_blurVertexConstantBuffer = device->CreateConstantBuffer(ResourceName("BlurVCB"), NULL, sizeof(BlurVertexConstantBuffer), true);
    m_blurPixelConstantBuffer  = device->CreateConstantBuffer(ResourceName("BlurPCB"), NULL, sizeof(BlurPixelConstantBuffer), true);

    TextureSamplerSetup samplerSetup;
    samplerSetup.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
    samplerSetup.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;
    //samplerSetup.m_interpolate = false;
    m_blurTextureSampler = device->CreateTextureSampler(samplerSetup, 1); // TODO: bad sampler? should we have a point sampler instead?

    BlendStateSetup blendSetup;
    blendSetup.AdditiveBlend = true;
    m_addBlend = device->CreateBlendState(ResourceName("BlurAddBlend"), blendSetup);

    RegisterRangedFloat("PostProc.Bloom.Value", m_value, 0, 2);
}

Bloom::~Bloom()
{
    delete m_addBlend;

    delete m_blurTextureSampler;
    delete m_blurVertexConstantBuffer;
    delete m_blurPixelConstantBuffer;

    delete m_blurEffect;

    TextureManager::Free(m_hOutput);
    TextureManager::Free(m_vOutput);
}

void Bloom::Render(Device* device, Texture* source, Texture* target)
{
    device->PushDebugEvent("Bloom");

    device->PushDebugEvent("HBlur");
    Blur(device, source, m_hOutput, 1.0f, 0.0f, 1.0f);
    device->PopDebugEvent();

    device->PushDebugEvent("VBlur");
    Blur(device, m_hOutput, m_vOutput, 0.0f, 1.0f, m_value);
    device->PopDebugEvent();

    device->PushDebugEvent("Add");
#if 0
    device->CopyTexture(source, target); // bit lame: hopefully we can get effect stack to support effects like this, where we effectively don't need a target
#else
    Texture* mrt[] = { target };
    device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), NULL);
    device->SetPixelShaderResource(0, source, m_blurTextureSampler);
    device->RenderFullScreenShader(Device::FullScreenShader_Copy);
#endif
    Add(device, m_vOutput, target);
    device->PopDebugEvent();

    device->PopDebugEvent();
}

void Bloom::Blur(Device* device, Texture* inBuffer, Texture* outBuffer, float xMul, float yMul, float lumMul)
{
    Texture* mrt[] = { outBuffer };
    device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), NULL);

    {
        Device::ConstantBufferMapHelper<BlurVertexConstantBuffer> helper(device, m_blurVertexConstantBuffer);
        BlurVertexConstantBuffer* data = helper.GetData();

        data->m_pixelSize.x = (1.0f / (float)outBuffer->GetWidth() ) * xMul;
        data->m_pixelSize.y = (1.0f / (float)outBuffer->GetHeight()) * yMul;
    }
    device->SetVertexConstantBuffer(Device::VertexConstantBufferID_PostProcess, m_blurVertexConstantBuffer);

    {
        Device::ConstantBufferMapHelper<BlurPixelConstantBuffer> helper(device, m_blurPixelConstantBuffer);
        BlurPixelConstantBuffer* data = helper.GetData();

        data->m_multiplier = lumMul;
    }
    device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PostProcess, m_blurPixelConstantBuffer);

    device->SetPixelShaderResource(0, inBuffer, m_blurTextureSampler);

    m_blurEffect->Render(device);
}

void Bloom::Add(Device* device, Texture* vBlur, Texture* outBuffer)
{
    Texture* mrt[] = { outBuffer };
    device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), NULL);

    device->SetPixelShaderResource(0, vBlur, m_blurTextureSampler);

    device->PushBlendState(m_addBlend);
    device->RenderFullScreenShader(Device::FullScreenShader_CopyRRR);
    device->PopBlendState();
}
