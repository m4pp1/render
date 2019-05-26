#include "stdafx.h"
#include "Renderer/Feature/FullScreenEffect.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"
#include "RenderAPI/Base/Shader/VertexShader.h"
#include "RenderAPI/Base/Shader/PixelShader.h"
#include "RenderAPI/Base/Buffer/VertexLayout.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Device.h"

FullScreenEffect::QuadVertex FullScreenEffect::s_quadVertexBuffer[FullScreenEffect::QuadVertex::Num] =
{
    //  m_position                  m_texCoord (nb. v is flipped)
    { DirectX::XMFLOAT2(-1, -1),  DirectX::XMFLOAT2(0, 1) },
    { DirectX::XMFLOAT2(-1,  1),  DirectX::XMFLOAT2(0, 0) },
    { DirectX::XMFLOAT2( 1, -1),  DirectX::XMFLOAT2(1, 1) },
    { DirectX::XMFLOAT2( 1,  1),  DirectX::XMFLOAT2(1, 0) },
};

#ifdef DEBUG_ALLOW_SHADER_REBUILD
std::vector<FullScreenEffect*> g_allEffect;
#endif

FullScreenEffect::FullScreenEffect(Device* device, const std::string& vertexShaderName, const std::string& pixelShaderName, const std::vector<std::string>& defines)
{
    ShaderCodeSetup vertexSetup(ShaderType_Vert, vertexShaderName.c_str(), nullptr, true);
    ShaderCodeSetup pixelSetup(ShaderType_Frag, pixelShaderName.c_str(), nullptr, true);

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

    #ifdef DEBUG_ALLOW_SHADER_REBUILD
    g_allEffect.push_back(this);
    #endif
}

FullScreenEffect::~FullScreenEffect()
{
    #ifdef DEBUG_ALLOW_SHADER_REBUILD
    std::vector<FullScreenEffect*>::iterator iter = std::find(g_allEffect.begin(), g_allEffect.end(), this);
    assert(iter != g_allEffect.end());
    g_allEffect.erase(iter);
    #endif

    delete m_pixelShader;
    delete m_vertexShader;
    delete m_vertexBuffer;
}

void FullScreenEffect::RebuildAllShaders(Device* device)
{
#ifdef DEBUG_ALLOW_SHADER_REBUILD
    for (std::vector<FullScreenEffect*>::iterator iter = g_allEffect.begin(); iter != g_allEffect.end(); ++iter)
    {
        FullScreenEffect* effect = *iter;

        device->RecompileShaders(
            &effect->m_vertexShader,
            &effect->m_pixelShader);
    }
#endif
}

void FullScreenEffect::Render(Device* device)
{
    device->SetVertexShader(m_vertexShader);
    device->SetPixelShader(m_pixelShader);
    device->SetVertexBuffer(m_vertexBuffer);
    device->SetTopology(DeviceTopology_TriStrip);
    device->Draw(4, 0);
}
