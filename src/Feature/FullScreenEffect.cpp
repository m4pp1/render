#include "stdafx.h"
#include "Feature/FullScreenEffect.h"

#include "Device.h"
#include "Shader/ShaderCode.h"
#include "Shader/ShaderCodeSetup.h"
#include "Shader/VertexShader.h"
#include "Shader/PixelShader.h"
#include "Buffer/VertexLayout.h"
#include "Buffer/VertexLayoutSetup.h"
#include "Buffer/VertexBuffer.h"

FullScreenEffect::QuadVertex FullScreenEffect::s_quadVertexBuffer[FullScreenEffect::QuadVertex::Num] =
{
    //  m_position                  m_texCoord (nb. v is flipped)
    { DirectX::XMFLOAT2(-1, -1),  DirectX::XMFLOAT2(0, 1) },
    { DirectX::XMFLOAT2(-1,  1),  DirectX::XMFLOAT2(0, 0) },
    { DirectX::XMFLOAT2( 1, -1),  DirectX::XMFLOAT2(1, 1) },
    { DirectX::XMFLOAT2( 1,  1),  DirectX::XMFLOAT2(1, 0) },
};

FullScreenEffect::FullScreenEffect(Device* device, const std::string& vertexShaderName, const std::string& pixelShaderName, const std::vector<std::string>& defines)
{
    ShaderCodeSetup vertexSetup(ShaderType_Vertex, vertexShaderName.c_str(), true);
    ShaderCodeSetup pixelSetup(ShaderType_Pixel, pixelShaderName.c_str(), true);

    for (std::vector<std::string>::const_iterator iter = defines.begin(); iter != defines.end(); ++iter)
    {
        vertexSetup.AddDefine(iter->c_str(), "1");
        pixelSetup.AddDefine(iter->c_str(), "1");
    }

    std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertexSetup));
    std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(pixelSetup));

    VertexLayoutSetup layoutSetup;
    layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float2);
    layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);

    std::unique_ptr<VertexLayout> layout = std::unique_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertexShaderCode.get()));
    assert(layout->GetStructSize() == sizeof(QuadVertex));

    m_vertexShader = device->CreateVertexShader(vertexShaderCode.get());
    m_pixelShader = device->CreatePixelShader(pixelShaderCode.get());

    std::string vbName = pixelShaderName;
    vbName.append("VB");

    m_vertexBuffer = device->CreateVertexBuffer(ResourceName(vbName.c_str()), s_quadVertexBuffer, (UINT)layout->GetStructSize(), QuadVertex::Num, layout.get(), true);
    assert(layout->GetStructSize() * QuadVertex::Num == sizeof(s_quadVertexBuffer));
}

FullScreenEffect::~FullScreenEffect()
{
    delete m_pixelShader;
    delete m_vertexShader;
    delete m_vertexBuffer;
}

void FullScreenEffect::Render(Device* device)
{
    device->SetVertexShader(m_vertexShader);
    device->SetPixelShader(m_pixelShader);
    device->SetVertexBuffer(m_vertexBuffer);
    device->SetTopology(Device::Topology_TriStrip);
    device->Draw(4, 0);
}
