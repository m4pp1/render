// currently we don't have instance rendering, so passIndex use SetObjectRenderData().
// dx11 doesn't support quads, so we're restricted to using tris.
#include "stdafx.h"
#include "Renderer/DebugUtil/DebugBounds.h"
#include "Maths/Bounds.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Device.h"

namespace DebugBounds
{
    Device* g_device;
    const size_t NumPass = 2;
    PipelineState* g_pipelineState[NumPass];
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

    struct Pass
    {
        DirectX::XMMATRIX g_data[MaxBounds];
        size_t g_numData;
    } g_pass[NumPass];

    void Init(Device* device)
    {
        g_device = device;

        ShaderCodeSetup vertSetup(ShaderType_Vert, "GenericVertex.hlsl");
        ShaderCodeSetup fragSetup(ShaderType_Frag, "GenericPixel.hlsl");

        VertexLayoutSetup layoutSetup;
        layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
        layoutSetup.Add(VertexLayoutSetup::Semantic_Padding,  0, VertexLayoutSetup::Format_Float2);
        layoutSetup.Add(VertexLayoutSetup::Semantic_Padding,  0, VertexLayoutSetup::Format_Float3);

        for (int passIndex = 0; passIndex < NumPass; ++passIndex)
        {
            PipelineStateSetup pipelineStateSetup(layoutSetup, vertSetup, fragSetup, DeviceTopology_TriList);
            pipelineStateSetup.m_rasterisation.m_wireframe = true;
            pipelineStateSetup.m_depthStencil.m_depthTest = (passIndex == 1);
            g_pipelineState[passIndex] = device->CreatePipelineState(ResourceName("Bounds"), pipelineStateSetup);
        }

        g_vertexBuffer = device->CreateVertexBuffer(ResourceName("boundsVB"), &g_vertices, (UINT)sizeof(Vertex), ARRAYSIZE(g_vertices), layoutSetup, true);
    }

    void Done()
    {
        delete g_vertexBuffer;
        
        for (int passIndex = 0; passIndex < NumPass; ++passIndex)
            g_device->DestroyPipelineState(g_pipelineState[passIndex]);

        g_device = NULL;
    }

    void BeginView()
    {
        for (int pass = 0; pass < NumPass; ++pass)
            g_pass[pass].g_numData = 0;
    }

    void Queue(const Bounds& bounds, const DirectX::XMMATRIX& transform, const bool depthTest)
    {
        Pass& pass = g_pass[depthTest ? 1 : 0];

        if (pass.g_numData < MaxBounds)
        {
            DirectX::XMVECTOR centre = bounds.CalcCentre();
            DirectX::XMVECTOR extent = DirectX::XMVectorSubtract(bounds.GetMax(), centre);

            DirectX::XMMATRIX matrix;
            matrix = DirectX::XMMatrixScalingFromVector(extent);
            matrix *= DirectX::XMMatrixTranslationFromVector(centre);
            matrix *= transform;

            pass.g_data[pass.g_numData++] = matrix;
        }
    }

    void RenderAll()
    {
        ScopedDebugEvent scope(g_device, "Bounds");

        for (int passIndex = 0; passIndex < NumPass; ++passIndex)
        {
            const Pass& pass = g_pass[passIndex];

            g_device->SetPipelineState(g_pipelineState[passIndex]);
            g_device->SetVertexBuffer(g_vertexBuffer);

            for (int i = 0; i < pass.g_numData; ++i)
            {
                g_device->SetObjectRenderData(ObjectRenderData((glm::matrix&)pass.g_data[i]));
                g_device->Draw((UINT)ARRAY_SIZE(g_vertices), 0);
            }
        }
    }
}