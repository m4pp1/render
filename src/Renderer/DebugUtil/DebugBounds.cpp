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

    const float s = 1.0f;// 0.5f;
    Vertex g_vertices[] =
    {
        // front
        { {-s,  s, -s}, {0.00, 0.00}, { 0.00,  0.00, -1.00} },
        { { s,  s, -s}, {1.00, 0.00}, { 0.00,  0.00, -1.00} },
        { {-s, -s, -s}, {0.00, 1.00}, { 0.00,  0.00, -1.00} },
        { {-s, -s, -s}, {0.00, 1.00}, { 0.00,  0.00, -1.00} },
        { { s,  s, -s}, {1.00, 0.00}, { 0.00,  0.00, -1.00} },
        { { s, -s, -s}, {1.00, 1.00}, { 0.00,  0.00, -1.00} },

        // left
        { {-s,  s,  s}, {0.00, 0.00}, {-1.00,  0.00,  0.00} },
        { {-s,  s, -s}, {1.00, 0.00}, {-1.00,  0.00,  0.00} },
        { {-s, -s,  s}, {0.00, 1.00}, {-1.00,  0.00,  0.00} },
        { {-s, -s,  s}, {0.00, 1.00}, {-1.00,  0.00,  0.00} },
        { {-s,  s, -s}, {1.00, 0.00}, {-1.00,  0.00,  0.00} },
        { {-s, -s, -s}, {1.00, 1.00}, {-1.00,  0.00,  0.00} },

        // back
        { { s, -s,  s}, {0.00, 0.00}, { 0.00,  0.00,  1.00} },
        { { s,  s,  s}, {1.00, 0.00}, { 0.00,  0.00,  1.00} },
        { {-s, -s,  s}, {0.00, 1.00}, { 0.00,  0.00,  1.00} },
        { {-s, -s,  s}, {0.00, 1.00}, { 0.00,  0.00,  1.00} },
        { { s,  s,  s}, {1.00, 0.00}, { 0.00,  0.00,  1.00} },
        { {-s,  s,  s}, {1.00, 1.00}, { 0.00,  0.00,  1.00} },

        // right
        { { s, -s, -s}, {0.00, 0.00}, { 1.00,  0.00,  0.00} },
        { { s,  s, -s}, {1.00, 0.00}, { 1.00,  0.00,  0.00} },
        { { s, -s,  s}, {0.00, 1.00}, { 1.00,  0.00,  0.00} },
        { { s, -s,  s}, {0.00, 1.00}, { 1.00,  0.00,  0.00} },
        { { s,  s, -s}, {1.00, 0.00}, { 1.00,  0.00,  0.00} },
        { { s,  s,  s}, {1.00, 1.00}, { 1.00,  0.00,  0.00} },

        // top
        { {-s,  s,  s}, {0.00, 0.00}, { 0.00,  1.00,  0.00} },
        { { s,  s,  s}, {1.00, 0.00}, { 0.00,  1.00,  0.00} },
        { {-s,  s, -s}, {0.00, 1.00}, { 0.00,  1.00,  0.00} },
        { {-s,  s, -s}, {0.00, 1.00}, { 0.00,  1.00,  0.00} },
        { { s,  s,  s}, {1.00, 0.00}, { 0.00,  1.00,  0.00} },
        { { s,  s, -s}, {1.00, 1.00}, { 0.00,  1.00,  0.00} },

        // bottom
        { { s, -s, -s}, {0.00, 0.00}, { 0.00, -1.00,  0.00} },
        { { s, -s,  s}, {1.00, 0.00}, { 0.00, -1.00,  0.00} },
        { {-s, -s, -s}, {0.00, 1.00}, { 0.00, -1.00,  0.00} },
        { {-s, -s, -s}, {0.00, 1.00}, { 0.00, -1.00,  0.00} },
        { { s, -s,  s}, {1.00, 0.00}, { 0.00, -1.00,  0.00} },
        { {-s, -s,  s}, {1.00, 1.00}, { 0.00, -1.00,  0.00} },
    };

    DirectX::XMMATRIX g_data[MaxBounds];
    size_t g_numData = 0;

    void Init(Device* device)
    {
        g_device = device;

        ShaderCodeSetup vertSetup(ShaderType_Vert, "GenericVertex.hlsl");
        ShaderCodeSetup fragSetup(ShaderType_Frag, "GenericPixel.hlsl");

        std::shared_ptr<ShaderCode> vertShaderCode = std::shared_ptr<ShaderCode>(device->Compile(vertSetup));
        std::shared_ptr<ShaderCode> fragShaderCode = std::shared_ptr<ShaderCode>(device->Compile(fragSetup));

        VertexLayoutSetup layoutSetup;
        layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
        layoutSetup.Add(VertexLayoutSetup::Semantic_Padding,  0, VertexLayoutSetup::Format_Float2);
        layoutSetup.Add(VertexLayoutSetup::Semantic_Padding,  0, VertexLayoutSetup::Format_Float3);
        std::shared_ptr<VertexLayout> layout = std::shared_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertShaderCode.get()));

        assert(layout->GetStructSize() == sizeof(Vertex));

        PipelineStateSetup pipelineStateSetup(vertShaderCode, fragShaderCode, layout, DeviceTopology_TriList);
        pipelineStateSetup.m_rasterisation.m_wireframe = true;
        pipelineStateSetup.m_depthStencil.m_depthTest = false;
        g_pipelineState = device->CreatePipelineState(ResourceName("Bounds"), pipelineStateSetup);

        g_vertexBuffer = device->CreateVertexBuffer(ResourceName("boundsVB"), &g_vertices, (UINT)sizeof(Vertex), ARRAYSIZE(g_vertices), layout.get(), true);
    }

    void Done()
    {
        delete g_vertexBuffer;
        g_device->DestroyPipelineState(g_pipelineState);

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