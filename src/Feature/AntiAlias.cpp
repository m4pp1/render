#include "stdafx.h"
#include "Feature/AntiAlias.h"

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

AntiAlias::AntiAlias(Device* device)
    :   m_device(device)
    ,   m_enabled(true)
{
    // create a render target compatible with the back buffer
    m_targetLighting = device->CreateBackBufferCompatibleRenderTarget(ResourceName("LightingTarget"));

    ShaderCodeSetup vertexSetup(ShaderType_Vertex, "AntiAliasVertex.hlsl", true);
    ShaderCodeSetup pixelSetup(ShaderType_Pixel, "AntiAliasPixel.hlsl", true);
    std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertexSetup));
    std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(pixelSetup));

    VertexLayoutSetup layoutSetup;
    layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float2);
    layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);

    std::unique_ptr<VertexLayout> layout = std::unique_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertexShaderCode.get()));
    assert(layout->GetStructSize() == sizeof(Device::FullScreenQuadVertex));

    m_antiAliasVertexShader = device->CreateVertexShader(vertexShaderCode.get());
    m_antiAliasPixelShader = device->CreatePixelShader(pixelShaderCode.get());

    m_antiAliasVertexBuffer = device->CreateVertexBuffer(ResourceName("AAVB"), Device::s_fullScreenQuadVertexBuffer, (UINT)layout->GetStructSize(), Device::FullScreenQuadVertex::Num, layout.get(), true);
    assert(layout->GetStructSize() * Device::FullScreenQuadVertex::Num == sizeof(Device::s_fullScreenQuadVertexBuffer));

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
    delete m_antiAliasPixelShader;
    delete m_antiAliasVertexShader;
    delete m_antiAliasVertexBuffer;

    delete m_targetLighting;
}

void AntiAlias::ApplyAntiAliasToBackBuffer(Texture* backBuffer, Texture* deferredNormal)
{
    ScopedDebugEvent marker(m_device, "AntiAlias");

    m_enabled = (GetAsyncKeyState(VK_CONTROL) == 0);

    if (m_enabled)
    {
        // target: back buffer
        Texture* mrt[] =
        {
            backBuffer
        };
        m_device->SetRenderTargets(mrt, sizeof(mrt) / sizeof(mrt[0]), NULL);

        //
        m_device->SetShaderResource(0, deferredNormal, m_antiAliasTextureSampler);
        m_device->SetShaderResource(1, m_targetLighting, m_antiAliasTextureSampler);

        //
        m_device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PerFrame, m_antiAliasConstantBuffer);

        // set shaders, buffer, and draw
        m_device->SetVertexShader(m_antiAliasVertexShader);
        m_device->SetPixelShader(m_antiAliasPixelShader);
        m_device->SetVertexBuffer(m_antiAliasVertexBuffer);

        m_device->SetTopology(Device::Topology_TriStrip);
        m_device->Draw(4, 0);

    }
    else
    {
        // simple copy
        m_device->CopyTexture(m_targetLighting, backBuffer);
    }
}
