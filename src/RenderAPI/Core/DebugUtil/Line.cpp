#pragma once
#include "stdafx.h"
#include "RenderAPI/Core/DebugUtil//Line.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/Shader/VertexShader.h"
#include "RenderAPI/Base/Shader/PixelShader.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Buffer/VertexLayout.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Device.h"

namespace Line
{
    Device* g_device;
    VertexShader* g_vertexShader;
    PixelShader* g_pixelShader;
    VertexBuffer* g_vertexBuffer;

    const size_t MaxLines = 256;
    const size_t MaxVertices = MaxLines * 2;

    struct Vertex
    {
        DirectX::XMFLOAT3   position;
        DirectX::XMFLOAT4   colour;
    } g_vertices[MaxVertices];
    size_t g_numVertices = 0;

    void Init(Device* device)
    {
        g_device = device;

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

        g_vertexShader = device->CreateVertexShader(vertexShaderCode.get());
        g_pixelShader = device->CreatePixelShader(pixelShaderCode.get());

        g_vertexBuffer = device->CreateVertexBuffer(ResourceName("lineVB"), &g_vertices, (UINT)sizeof(Vertex), ARRAYSIZE(g_vertices), layout.get(), true);
    }

    void Done()
    {
        delete g_vertexBuffer;
        delete g_vertexShader;
        delete g_pixelShader;

        g_device = NULL;
    }

    void BeginFrame()
    {
        g_numVertices = 0;
    }

    void Queue3D(DirectX::XMVECTOR start, DirectX::XMVECTOR end)
    {
        Vertex* vertexCur = &g_vertices[g_numVertices];
        Vertex* vertexEnd = &g_vertices[MaxVertices];

        if (vertexCur + 2 <= vertexEnd)
        {
            DirectX::XMStoreFloat3(&(vertexCur[0].position), start);
            DirectX::XMStoreFloat3(&(vertexCur[1].position), end);
            vertexCur[0].colour = vertexCur[1].colour = DirectX::XMFLOAT4(1, 0, 0, 1); // TODO: for this to be necessary, it means that the initial data wasn't uploaded
            g_numVertices += 2;
        }
        // else warning: overflowed
    }

    void RenderAll()
    {
        ScopedDebugEvent scope(g_device, "Lines");

        Vertex* vertex = (Vertex*)g_device->Map(g_vertexBuffer);
        memcpy(vertex, &g_vertices[0], sizeof(Vertex) * g_numVertices);
        g_device->Unmap(g_vertexBuffer);

        g_device->SetObjectRenderData(ObjectRenderData());
        g_device->SetVertexShader(g_vertexShader);
        g_device->SetPixelShader(g_pixelShader);
        g_device->SetVertexBuffer(g_vertexBuffer);
        g_device->SetTopology(Device::Topology_LineList);
        g_device->Draw((UINT)g_numVertices, 0);
    }
}