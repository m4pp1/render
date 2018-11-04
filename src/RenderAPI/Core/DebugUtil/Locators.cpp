#include "stdafx.h"
#include "RenderAPI/Core/DebugUtil//Locators.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/Shader/VertexShader.h"
#include "RenderAPI/Base/Shader/PixelShader.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Buffer/VertexLayout.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Device.h"

namespace Locators
{
    Device* m_device;
    VertexShader* m_vertexShader;
    PixelShader* m_pixelShader;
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

    const size_t MaxLocators = 256;

    DirectX::XMMATRIX g_locators[MaxLocators];
    size_t g_numLocators = 0;

    void Init(Device* device)
    {
        m_device = device;

        ShaderCodeSetup vertexSetup(ShaderType_Vertex, "SimpleVertex.hlsl");
        ShaderCodeSetup pixelSetup(ShaderType_Pixel, "SimplePixel.hlsl");

        vertexSetup.AddDefine("VERTEX_COLOURS", "1");
        pixelSetup.AddDefine("VERTEX_COLOURS", "1");

        std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertexSetup));
        std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(pixelSetup));

        VertexLayoutSetup layoutSetup;
        layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
        layoutSetup.Add(VertexLayoutSetup::Semantic_Colour, 0, VertexLayoutSetup::Format_Float4);
        std::unique_ptr<VertexLayout> layout = std::unique_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertexShaderCode.get()));

        assert(layout->GetStructSize() == sizeof(Vertex));

        m_vertexShader = device->CreateVertexShader(vertexShaderCode.get());
        m_pixelShader = device->CreatePixelShader(pixelShaderCode.get());

        m_vertexBuffer = device->CreateVertexBuffer(ResourceName("locatorVB"), &g_vertices, (UINT)sizeof(Vertex), ARRAYSIZE(g_vertices), layout.get(), false);
    }

    void Done()
    {
        delete m_vertexBuffer;
        delete m_vertexShader;
        delete m_pixelShader;

        m_device = NULL;
    }

    void BeginFrame()
    {
        g_numLocators = 0;
    }

    void Queue(const DirectX::XMMATRIX& matrix)
    {
        DirectX::XMMATRIX* matrixCur = &g_locators[g_numLocators];
        DirectX::XMMATRIX* matrixEnd = &g_locators[MaxLocators];

        if (matrixCur < matrixEnd)
        {
            *matrixCur = matrix;
            g_numLocators++;
        }
        // else warning: overflowed
    }

    void RenderAll()
    {
        // nb. if the lines were transformed, we could collapese this into a single draw call
        // this is only a debug feature so as a concession to RenderDoc noise, i've just grouped them
        ScopedDebugEvent scope(m_device, "Locators");

        m_device->SetVertexShader(m_vertexShader);
        m_device->SetPixelShader(m_pixelShader);
        m_device->SetVertexBuffer(m_vertexBuffer);
        m_device->SetTopology(Device::Topology_LineList);

        for (DirectX::XMMATRIX* matrix = &g_locators[0]; matrix < &g_locators[g_numLocators]; ++matrix)
        {
            m_device->SetObjectRenderData(ObjectRenderData(*matrix));
            m_device->Draw(6, 0);
        }
    }
}