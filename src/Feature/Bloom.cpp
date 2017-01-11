#include "stdafx.h"
#include "Feature/Bloom.h"

#include "Device.h"
#include "Shader/ShaderCode.h"
#include "Shader/ShaderCodeSetup.h"
#include "Shader/VertexShader.h"
#include "Shader/PixelShader.h"
#include "Buffer/VertexLayout.h"
#include "Buffer/VertexLayoutSetup.h"
#include "Buffer/ConstantBuffer.h"
#include "Buffer/VertexBuffer.h"
#include "Texture/TextureSampler.h"
#include "Texture/Texture.h"
#include "State/BlendState.h"

Bloom::Bloom(Device* device)
    :   m_device(device)
{
    // nb. these could be mono textures
    // probably increasing the bit depth would help too
    m_hOutput = device->CreateRenderTarget(ResourceName("HBlur"), device->GetWidth() / 4, device->GetHeight() / 4);
    m_vOutput = device->CreateRenderTarget(ResourceName("VBlur"), device->GetWidth() / 4, device->GetHeight() / 4);

    ShaderCodeSetup vertexSetup(ShaderType_Vertex, "BlurVertex.hlsl", true);
    ShaderCodeSetup pixelSetup(ShaderType_Pixel, "BlurPixel.hlsl", true);
    std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertexSetup));
    std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(pixelSetup));

    VertexLayoutSetup layoutSetup;
    layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float2);
    layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);

    std::unique_ptr<VertexLayout> layout = std::unique_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertexShaderCode.get()));
    assert(layout->GetStructSize() == sizeof(Device::FullScreenQuadVertex));

    m_blurVertexShader = device->CreateVertexShader(vertexShaderCode.get());
    m_blurPixelShader = device->CreatePixelShader(pixelShaderCode.get());

    m_blurVertexBuffer = device->CreateVertexBuffer(ResourceName("BlurVB"), Device::s_fullScreenQuadVertexBuffer, (UINT)layout->GetStructSize(), Device::FullScreenQuadVertex::Num, layout.get(), true);
    assert(layout->GetStructSize() * Device::FullScreenQuadVertex::Num == sizeof(Device::s_fullScreenQuadVertexBuffer));

    m_blurConstantBuffer = device->CreateConstantBuffer(ResourceName("BlurCB"), NULL, sizeof(BlurConstantBuffer), true);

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

    delete m_hOutput;
    delete m_vOutput;

    delete m_blurTextureSampler;
    delete m_blurConstantBuffer;
    delete m_blurPixelShader;
    delete m_blurVertexShader;
    delete m_blurVertexBuffer;
}

void Bloom::Apply(Texture* buffer)
{
    m_device->SetVertexShader(m_blurVertexShader);
    m_device->SetPixelShader(m_blurPixelShader);
    m_device->SetVertexBuffer(m_blurVertexBuffer);
    m_device->SetTopology(Device::Topology_TriStrip);

    m_device->PushDebugEvent("Bloom:HBlur");
    Blur(buffer, m_hOutput, 1.0f, 0.0f);
    m_device->PopDebugEvent();

    m_device->PushDebugEvent("Bloom:VBlur");
    Blur(m_hOutput, m_vOutput, 0.0f, 1.0f);
    m_device->PopDebugEvent();

    m_device->PushDebugEvent("Bloom:Add");
    Add(m_vOutput, buffer);
    m_device->PopDebugEvent();
}

void Bloom::Blur(Texture* inBuffer, Texture* outBuffer, float xMul, float yMul)
{
    Texture* mrt[] = { outBuffer };
    m_device->SetRenderTargets(mrt, sizeof(mrt) / sizeof(mrt[0]), NULL);

    {
        Device::ConstantBufferMapHelper<BlurConstantBuffer> helper(m_device, m_blurConstantBuffer);
        BlurConstantBuffer* data = helper.GetData();

        data->m_pixelSize.x = (1.0f / (float)outBuffer->GetWidth() ) * xMul;
        data->m_pixelSize.y = (1.0f / (float)outBuffer->GetHeight()) * yMul;
    }
    m_device->SetVertexConstantBuffer(Device::VertexConstantBufferID_PerFrame, m_blurConstantBuffer);

    m_device->SetShaderResource(0, inBuffer, m_blurTextureSampler);

    m_device->Draw(4, 0);
}

void Bloom::Add(Texture* vBlur, Texture* outBuffer)
{
    Texture* mrt[] = { outBuffer };
    m_device->SetRenderTargets(mrt, sizeof(mrt) / sizeof(mrt[0]), NULL);

    m_device->SetFullScreenShader(Device::FullScreenShader_Copy);

    m_device->SetShaderResource(0, vBlur, m_blurTextureSampler);

    m_device->PushBlendState(m_addBlend);
    m_device->Draw(4, 0);
    m_device->PopBlendState();
}
