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
    const size_t NumPass = 2;
    PipelineState* g_pipelineState[NumPass];
    VertexBuffer* g_vertexBuffer;

    const size_t MaxBounds = 256;
    const size_t MaxVertices = MaxBounds * 6 * 4;

    struct Vertex
    {
        glm::vec3   position;
        glm::vec2   uv;
        glm::vec3   normal;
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
        glm::matrix g_data[MaxBounds];
        size_t g_numData;
    } g_pass[NumPass];
    bool g_supportsWireframe;

    void Init(Device* device)
    {
        g_supportsWireframe = device->SupportsWireframe();

        ShaderCodeSetup vertSetup(ShaderType_Vert, "GenericVertex.hlsl");
        ShaderCodeSetup fragSetup(ShaderType_Frag, "GenericPixel.hlsl");

        VertexLayoutSetup layoutSetup;
        layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
        layoutSetup.Add(VertexLayoutSetup::Semantic_Padding,  0, VertexLayoutSetup::Format_Float2);
        layoutSetup.Add(VertexLayoutSetup::Semantic_Padding,  0, VertexLayoutSetup::Format_Float3);

        for (int passIndex = 0; passIndex < NumPass; ++passIndex)
        {
            PipelineStateSetup pipelineStateSetup(layoutSetup, vertSetup, fragSetup, DeviceTopology_TriList);
            pipelineStateSetup.m_rasterisation.m_wireframe = g_supportsWireframe;  // TODO: clealy this is not ideal. we'd have to refactor this to use lines
            pipelineStateSetup.m_depthStencil.m_depthTest = (passIndex == 1);
            g_pipelineState[passIndex] = device->CreatePipelineState(ResourceName("Bounds"), pipelineStateSetup);
        }

        g_vertexBuffer = device->CreateVertexBuffer(ResourceName("boundsVB"), &g_vertices, (uint)sizeof(Vertex), ARRAY_SIZE(g_vertices), layoutSetup, true);
    }

    void Done(Device* device)
    {
        delete g_vertexBuffer;
        
        for (int passIndex = 0; passIndex < NumPass; ++passIndex)
            device->DestroyPipelineState(g_pipelineState[passIndex]);
    }

    void BeginView()
    {
        for (int pass = 0; pass < NumPass; ++pass)
            g_pass[pass].g_numData = 0;
    }

    void Queue(const Bounds& bounds, const glm::matrix& transform, const bool depthTest)
    {
        Pass& pass = g_pass[depthTest ? 1 : 0];

        if (pass.g_numData < MaxBounds)
        {
            glm::vec3 centre = bounds.CalcCentre();
            glm::vec3 extent = bounds.GetMax() - centre;

            glm::matrix matrix;
            matrix = glm::scale(glm::identity_matrix(), extent);
            matrix = glm::mul(matrix, glm::translate(centre));
            matrix = glm::mul(matrix, transform);

            pass.g_data[pass.g_numData++] = matrix;
        }
    }

    void RenderAll(Device* device)
    {
        ScopedDebugEvent scope(device, "Bounds");

        for (int passIndex = 0; passIndex < NumPass; ++passIndex)
        {
            const Pass& pass = g_pass[passIndex];

            device->SetPipelineState(g_pipelineState[passIndex]);
            device->SetVertexBuffer(g_vertexBuffer);

            for (int i = 0; i < pass.g_numData; ++i)
            {
                device->SetObjectRenderData(ObjectRenderData(pass.g_data[i]));
                device->Draw((uint)ARRAY_SIZE(g_vertices), 0);
            }
        }
    }
}