// currently we don't have instance rendering, so i use SetObjectRenderData().
// dx11 doesn't support quads, so we're restricted to using tris.
#include "stdafx.h"
#include "Renderer/DebugUtil/DebugBounds.h"
#include "Maths/Bounds.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Buffer/VertexLayout.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Device.h"

namespace DebugBounds
{
    Device* g_device;
    PipelineState* g_pipelineState;
    VertexBuffer* g_vertexBuffer;

    const size_t MaxBounds = 256;
    const size_t MaxVertices = MaxBounds * 6 * 4;

    struct Vertex
    {
        DirectX::XMFLOAT3   position;
        DirectX::XMFLOAT2   uv;
        DirectX::XMFLOAT3   normal;
    };

    Vertex g_vertices[] =
    {
        // front
        { {-0.50,  0.50, -0.50}, {0.00, 0.00}, { 0.00,  0.00, -1.00} },
        { { 0.50,  0.50, -0.50}, {1.00, 0.00}, { 0.00,  0.00, -1.00} },
        { {-0.50, -0.50, -0.50}, {0.00, 1.00}, { 0.00,  0.00, -1.00} },
        { {-0.50, -0.50, -0.50}, {0.00, 1.00}, { 0.00,  0.00, -1.00} },
        { { 0.50,  0.50, -0.50}, {1.00, 0.00}, { 0.00,  0.00, -1.00} },
        { { 0.50, -0.50, -0.50}, {1.00, 1.00}, { 0.00,  0.00, -1.00} },

        // left
        { {-0.50,  0.50,  0.50}, {0.00, 0.00}, {-1.00,  0.00,  0.00} },
        { {-0.50,  0.50, -0.50}, {1.00, 0.00}, {-1.00,  0.00,  0.00} },
        { {-0.50, -0.50,  0.50}, {0.00, 1.00}, {-1.00,  0.00,  0.00} },
        { {-0.50, -0.50,  0.50}, {0.00, 1.00}, {-1.00,  0.00,  0.00} },
        { {-0.50,  0.50, -0.50}, {1.00, 0.00}, {-1.00,  0.00,  0.00} },
        { {-0.50, -0.50, -0.50}, {1.00, 1.00}, {-1.00,  0.00,  0.00} },

        // back
        { { 0.50, -0.50,  0.50}, {0.00, 0.00}, { 0.00,  0.00,  1.00} },
        { { 0.50,  0.50,  0.50}, {1.00, 0.00}, { 0.00,  0.00,  1.00} },
        { {-0.50, -0.50,  0.50}, {0.00, 1.00}, { 0.00,  0.00,  1.00} },
        { {-0.50, -0.50,  0.50}, {0.00, 1.00}, { 0.00,  0.00,  1.00} },
        { { 0.50,  0.50,  0.50}, {1.00, 0.00}, { 0.00,  0.00,  1.00} },
        { {-0.50,  0.50,  0.50}, {1.00, 1.00}, { 0.00,  0.00,  1.00} },

        // right
        { { 0.50, -0.50, -0.50}, {0.00, 0.00}, { 1.00,  0.00,  0.00} },
        { { 0.50,  0.50, -0.50}, {1.00, 0.00}, { 1.00,  0.00,  0.00} },
        { { 0.50, -0.50,  0.50}, {0.00, 1.00}, { 1.00,  0.00,  0.00} },
        { { 0.50, -0.50,  0.50}, {0.00, 1.00}, { 1.00,  0.00,  0.00} },
        { { 0.50,  0.50, -0.50}, {1.00, 0.00}, { 1.00,  0.00,  0.00} },
        { { 0.50,  0.50,  0.50}, {1.00, 1.00}, { 1.00,  0.00,  0.00} },

        // top
        { {-0.50,  0.50,  0.50}, {0.00, 0.00}, { 0.00,  1.00,  0.00} },
        { { 0.50,  0.50,  0.50}, {1.00, 0.00}, { 0.00,  1.00,  0.00} },
        { {-0.50,  0.50, -0.50}, {0.00, 1.00}, { 0.00,  1.00,  0.00} },
        { {-0.50,  0.50, -0.50}, {0.00, 1.00}, { 0.00,  1.00,  0.00} },
        { { 0.50,  0.50,  0.50}, {1.00, 0.00}, { 0.00,  1.00,  0.00} },
        { { 0.50,  0.50, -0.50}, {1.00, 1.00}, { 0.00,  1.00,  0.00} },

        // bottom
        { { 0.50, -0.50, -0.50}, {0.00, 0.00}, { 0.00, -1.00,  0.00} },
        { { 0.50, -0.50,  0.50}, {1.00, 0.00}, { 0.00, -1.00,  0.00} },
        { {-0.50, -0.50, -0.50}, {0.00, 1.00}, { 0.00, -1.00,  0.00} },
        { {-0.50, -0.50, -0.50}, {0.00, 1.00}, { 0.00, -1.00,  0.00} },
        { { 0.50, -0.50,  0.50}, {1.00, 0.00}, { 0.00, -1.00,  0.00} },
        { {-0.50, -0.50,  0.50}, {1.00, 1.00}, { 0.00, -1.00,  0.00} },
    };

    DirectX::XMMATRIX g_data[MaxBounds];
    size_t g_numData = 0;

    void Init(Device* device)
    {
        g_device = device;

        ShaderCodeSetup vertexSetup(ShaderType_Vert, "SimpleVertex.hlsl");
        ShaderCodeSetup pixelSetup(ShaderType_Frag, "SimplePixel.hlsl");

        std::shared_ptr<ShaderCode> vertexShaderCode = std::shared_ptr<ShaderCode>(device->Compile(vertexSetup));
        std::shared_ptr<ShaderCode> pixelShaderCode = std::shared_ptr<ShaderCode>(device->Compile(pixelSetup));

        VertexLayoutSetup layoutSetup;
        layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
        layoutSetup.Add(VertexLayoutSetup::Semantic_Padding,  0, VertexLayoutSetup::Format_Float2);
        layoutSetup.Add(VertexLayoutSetup::Semantic_Padding,  0, VertexLayoutSetup::Format_Float3);
        std::shared_ptr<VertexLayout> layout = std::shared_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertexShaderCode.get()));

        assert(layout->GetStructSize() == sizeof(Vertex));

        PipelineStateSetup pipelineStateSetup(vertexShaderCode, pixelShaderCode, layout, DeviceTopology_TriList);
        pipelineStateSetup.m_rasterisation.m_wireframe = true;
        g_pipelineState = device->CreatePipelineState(ResourceName("Bounds"), pipelineStateSetup);

        g_vertexBuffer = device->CreateVertexBuffer(ResourceName("boundsVB"), &g_vertices, (UINT)sizeof(Vertex), ARRAYSIZE(g_vertices), layout.get(), true);
    }

    void Done()
    {
        delete g_vertexBuffer;
        delete g_pipelineState;

        g_device = NULL;
    }

    void BeginView()
    {
        g_numData = 0;
    }

    void Queue(const Bounds& bounds, const DirectX::XMMATRIX& transform)
    {
        if (g_numData < MaxBounds)
        {
            DirectX::XMVECTOR centre = bounds.CalcCentre();
            DirectX::XMVECTOR extent = DirectX::XMVectorSubtract(bounds.GetMax(), centre);

            DirectX::XMMATRIX matrix;
            matrix = DirectX::XMMatrixScalingFromVector(extent);
            matrix *= DirectX::XMMatrixTranslationFromVector(centre);
            matrix *= transform;

            g_data[g_numData++] = matrix;
        }
    }

    void RenderAll()
    {
        ScopedDebugEvent scope(g_device, "Bounds");

        g_device->SetPipelineState(g_pipelineState);
        g_device->SetVertexBuffer(g_vertexBuffer);

        for(int i = 0; i < g_numData; ++i)
        {
            g_device->SetObjectRenderData(ObjectRenderData(g_data[i]));
            g_device->Draw((UINT)ARRAY_SIZE(g_vertices), 0);
        }
    }
}