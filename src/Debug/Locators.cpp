#include "stdafx.h"
#include "Locators.h"
#include "Device.h"
#include "Shader/ShaderCode.h"
#include "Shader/VertexShader.h"
#include "Shader/PixelShader.h"
#include "Buffer/VertexBuffer.h"
#include "Buffer/VertexLayout.h"
#include "Buffer/VertexLayoutSetup.h"

namespace Locators
{
    Device* m_device;
    ShaderCode* m_vertexShaderCode;
    ShaderCode* m_pixelShaderCode;
    VertexShader* m_vertexShader;
    PixelShader* m_pixelShader;
    VertexLayout* m_layout; // shouldn't need to keep this if refcounting done properly
    VertexBuffer* m_vertexBuffer;

    struct Vertex
    {
        DirectX::XMFLOAT3   position;
        DirectX::XMFLOAT4   colour;
    } g_vertices[] =
    {
        { DirectX::XMFLOAT3(0,0,0), DirectX::XMFLOAT4(1,0,0, 1) },
        { DirectX::XMFLOAT3(1,0,0), DirectX::XMFLOAT4(1,0,0, 1) },

        { DirectX::XMFLOAT3(0,0,0), DirectX::XMFLOAT4(0,1,0, 1) },
        { DirectX::XMFLOAT3(0,1,0), DirectX::XMFLOAT4(0,1,0, 1) },

        { DirectX::XMFLOAT3(0,0,0), DirectX::XMFLOAT4(0,0,1, 1) },
        { DirectX::XMFLOAT3(0,0,1), DirectX::XMFLOAT4(0,0,1, 1) },
    };

    void Init(Device* device)
    {
        m_device = device;

        ShaderCodeSetup vertexSetup(ShaderType_Vertex, L"SimpleVertex.hlsl");
        ShaderCodeSetup pixelSetup(ShaderType_Pixel, L"SimplePixel.hlsl");

        vertexSetup.AddDefine("VERTEX_COLOURS", "1");
        pixelSetup.AddDefine("VERTEX_COLOURS", "1");

        m_vertexShaderCode = device->Compile(vertexSetup);
        m_pixelShaderCode = device->Compile(pixelSetup);

        VertexLayoutSetup layoutSetup;
        layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
        layoutSetup.Add(VertexLayoutSetup::Semantic_Colour, 0, VertexLayoutSetup::Format_Float4);
        m_layout = device->CreateLayout(layoutSetup, m_vertexShaderCode);

        assert(m_layout->GetStructSize() == sizeof(Vertex));

        m_vertexShader = device->CreateVertexShader(m_vertexShaderCode);
        m_pixelShader = device->CreatePixelShader(m_pixelShaderCode);

        m_vertexBuffer = device->CreateVertexBuffer(&g_vertices, (UINT)sizeof(Vertex), ARRAYSIZE(g_vertices), m_layout, false);
    }

    void Done()
    {
        delete m_vertexBuffer;
        delete m_layout;
        delete m_vertexShader;
        delete m_pixelShader;
        delete m_vertexShaderCode;
        delete m_pixelShaderCode;

        m_device = NULL;
    }

    void Render(const DirectX::XMMATRIX& matrix)
    {
        m_device->SetPerObjectConstants(matrix, NULL);
        m_device->SetVertexShader(m_vertexShader);
        m_device->SetPixelShader(m_pixelShader);
        m_device->SetVertexBuffer(m_vertexBuffer);
        m_device->SetTopology(Device::Topology_LineList);
        m_device->Draw(6, 0);
    }
}