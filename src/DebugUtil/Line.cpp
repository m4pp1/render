#pragma once
#include "stdafx.h"
#include "Line.h"
#include "Device.h"
#include "Shader/ShaderCode.h"
#include "Shader/VertexShader.h"
#include "Shader/PixelShader.h"
#include "Buffer/VertexBuffer.h"
#include "Buffer/VertexLayout.h"
#include "Buffer/VertexLayoutSetup.h"

namespace Line
{
    Device* g_device;
    VertexShader* g_vertexShader;
    PixelShader* g_pixelShader;
    VertexBuffer* g_vertexBuffer;

    struct Vertex
    {
        DirectX::XMFLOAT3   position;
        DirectX::XMFLOAT4   colour;
    } g_vertices[] =
    {
        { DirectX::XMFLOAT3(0,0,0), DirectX::XMFLOAT4(1,0,0, 1) },
        { DirectX::XMFLOAT3(1,0,0), DirectX::XMFLOAT4(1,0,0, 1) },
    };

    void Init(Device* device)
    {
        g_device = device;

        ShaderCodeSetup vertexSetup(ShaderType_Vertex, L"SimpleVertex.hlsl");
        ShaderCodeSetup pixelSetup(ShaderType_Pixel, L"SimplePixel.hlsl");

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

    void Render3D(DirectX::XMVECTOR start, DirectX::XMVECTOR end)
    {
        // as text, this is horrifically bad for performance, but very usable
        Vertex* vertex = (Vertex*)g_device->Map(g_vertexBuffer);
        DirectX::XMStoreFloat3(&(vertex[0].position), start);
        DirectX::XMStoreFloat3(&(vertex[1].position), end);
        vertex[0].colour = vertex[1].colour = DirectX::XMFLOAT4(1, 0, 0, 1); // TODO: for this to be necessary, it means that the initial data wasn't uploaded
        g_device->Unmap(g_vertexBuffer);

        g_device->SetPerObjectConstants(DirectX::XMMatrixIdentity(), NULL);
        g_device->SetVertexShader(g_vertexShader);
        g_device->SetPixelShader(g_pixelShader);
        g_device->SetVertexBuffer(g_vertexBuffer);
        g_device->SetTopology(Device::Topology_LineList);
        g_device->Draw(2, 0);
    }
}