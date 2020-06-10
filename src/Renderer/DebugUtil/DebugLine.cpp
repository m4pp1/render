#include "stdafx.h"
#include "Renderer/DebugUtil/DebugLine.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Device.h"
#include "System/Log.h"

namespace DebugLine
{
    Device* g_device;
    PipelineState* g_pipelineState;
    VertexBuffer* g_vertexBuffer;

    const size_t MaxLines = 4096;
    const size_t MaxVertices = MaxLines * 2;

    struct Vertex
    {
        glm::vec3   position;
        glm::vec4   colour;
    } g_vertices[MaxVertices];
    size_t g_numVertices = 0;
    size_t g_numAttempted = 0;

    void Init(Device* device)
    {
        g_device = device;

        ShaderCodeSetup vertSetup(ShaderType_Vert, "GenericVertex.hlsl");
        ShaderCodeSetup fragSetup(ShaderType_Frag, "GenericPixel.hlsl");

        vertSetup.AddDefine("VERTEX_COLOURS", "1");
        fragSetup.AddDefine("VERTEX_COLOURS", "1");

        VertexLayoutSetup layoutSetup;
        layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
        layoutSetup.Add(VertexLayoutSetup::Semantic_Colour, 0, VertexLayoutSetup::Format_Float4);

        PipelineStateSetup pipelineStateSetup(layoutSetup, vertSetup, fragSetup, DeviceTopology_LineList);
        g_pipelineState = device->CreatePipelineState(ResourceName("Lines"), pipelineStateSetup);

        g_vertexBuffer = device->CreateVertexBuffer(ResourceName("lineVB"), &g_vertices, (UINT)sizeof(Vertex), ARRAY_SIZE(g_vertices), layoutSetup, true);
    }

    void Done()
    {
        delete g_vertexBuffer;
        g_device->DestroyPipelineState(g_pipelineState);

        g_device = NULL;
    }

    void BeginView()
    {
        g_numVertices = g_numAttempted = 0;
    }

    void Queue3D(const glm::vec3& start, const glm::vec3& end)
    {
        Vertex* vertexCur = &g_vertices[g_numVertices];
        Vertex* vertexEnd = &g_vertices[MaxVertices];

        if (vertexCur + 2 <= vertexEnd)
        {
            vertexCur[0].position = start;
            vertexCur[1].position = end;
            vertexCur[0].colour = vertexCur[1].colour = glm::vec4(1, 0, 0, 1); // TODO: for this to be necessary, it means that the initial data wasn't uploaded
            g_numVertices += 2;
        }

        g_numAttempted += 2;
    }

    void RenderAll()
    {
        ScopedDebugEvent scope(g_device, "Lines");

        if (g_numVertices)
        {
            Vertex* vertex = (Vertex*)g_device->Map(g_vertexBuffer);
            memcpy(vertex, &g_vertices[0], sizeof(Vertex) * g_numVertices);
            g_device->Unmap(g_vertexBuffer);

            g_device->SetObjectRenderData(ObjectRenderData());
            g_device->SetPipelineState(g_pipelineState);
            g_device->SetVertexBuffer(g_vertexBuffer);
            g_device->Draw((UINT)g_numVertices, 0);

            if (g_numAttempted > MaxVertices)
                Log("DebugLine overflowed %d>%d\n", g_numAttempted, MaxVertices);
        }
    }
}