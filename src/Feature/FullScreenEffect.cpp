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

FullScreenEffect::FullScreenEffect(Device* device, const std::string& vertexShaderName, const std::string& pixelShaderName, const std::vector<std::string>& defines)
{
    ShaderCodeSetup vertexSetup(ShaderType_Vertex, vertexShaderName.c_str(), true);
    ShaderCodeSetup pixelSetup(ShaderType_Pixel, pixelShaderName.c_str(), true);

    std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertexSetup));
    std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(pixelSetup));

    VertexLayoutSetup layoutSetup;
    layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float2);
    layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);

    std::unique_ptr<VertexLayout> layout = std::unique_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertexShaderCode.get()));
    assert(layout->GetStructSize() == sizeof(Device::FullScreenQuadVertex));

    m_vertexShader = device->CreateVertexShader(vertexShaderCode.get());
    m_pixelShader = device->CreatePixelShader(pixelShaderCode.get());

    std::string vbName = pixelShaderName;
    vbName.append("VB");

    m_vertexBuffer = device->CreateVertexBuffer(ResourceName(vbName.c_str()), Device::s_fullScreenQuadVertexBuffer, (UINT)layout->GetStructSize(), Device::FullScreenQuadVertex::Num, layout.get(), true);
    assert(layout->GetStructSize() * Device::FullScreenQuadVertex::Num == sizeof(Device::s_fullScreenQuadVertexBuffer));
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
