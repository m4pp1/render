#include "stdafx.h"
#include "Renderer/DebugUtil//DebugLocator.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Buffer/VertexLayout.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Device.h"

namespace DebugLocator
{
    Device* g_device;
    PipelineState* g_pipelineState;
    VertexBuffer* g_vertexBuffer;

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
        g_device = device;

        ShaderCodeSetup vertexSetup(ShaderType_Vert, "SimpleVertex.hlsl");
        ShaderCodeSetup pixelSetup(ShaderType_Frag, "SimplePixel.hlsl");

        vertexSetup.AddDefine("VERTEX_COLOURS", "1");
        pixelSetup.AddDefine("VERTEX_COLOURS", "1");

        std::shared_ptr<ShaderCode> vertexShaderCode = std::shared_ptr<ShaderCode>(device->Compile(vertexSetup));
        std::shared_ptr<ShaderCode> pixelShaderCode  = std::shared_ptr<ShaderCode>(device->Compile(pixelSetup));

        VertexLayoutSetup layoutSetup;
        layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
        layoutSetup.Add(VertexLayoutSetup::Semantic_Colour, 0, VertexLayoutSetup::Format_Float4);
        std::shared_ptr<VertexLayout> layout = std::shared_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertexShaderCode.get()));

        assert(layout->GetStructSize() == sizeof(Vertex));

        PipelineStateSetup pipelineStateSetup(vertexShaderCode, pixelShaderCode, layout, DeviceTopology_LineList);
        g_pipelineState = device->CreatePipelineState(ResourceName("locators"), pipelineStateSetup);

        g_vertexBuffer = device->CreateVertexBuffer(ResourceName("locatorVB"), &g_vertices, (UINT)sizeof(Vertex), ARRAYSIZE(g_vertices), layout.get(), false);
    }

    void Done()
    {
        delete g_vertexBuffer;
        delete g_pipelineState;

        g_device = NULL;
    }

    void BeginView()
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
        ScopedDebugEvent scope(g_device, "Locators");

        g_device->SetPipelineState(g_pipelineState);
        g_device->SetVertexBuffer(g_vertexBuffer);
        g_device->SetTopology(DeviceTopology_LineList);

        for (DirectX::XMMATRIX* matrix = &g_locators[0]; matrix < &g_locators[g_numLocators]; ++matrix)
        {
            g_device->SetObjectRenderData(ObjectRenderData(*matrix));
            g_device->Draw(6, 0);
        }
    }
}