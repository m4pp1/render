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
        ShaderCodeSetup vertSetup(ShaderType_Vert, "GenericVertex.hlsl");
        ShaderCodeSetup fragSetup(ShaderType_Frag, "GenericPixel.hlsl");

        vertSetup.AddDefine("VERTEX_COLOURS", "1");
        fragSetup.AddDefine("VERTEX_COLOURS", "1");

        VertexLayoutSetup layoutSetup;
        layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
        layoutSetup.Add(VertexLayoutSetup::Semantic_Colour, 0, VertexLayoutSetup::Format_Float4);

        PipelineStateSetup pipelineStateSetup(layoutSetup, vertSetup, fragSetup, DeviceTopology_LineList);
        g_pipelineState = device->CreatePipelineState(ResourceName("Lines"), pipelineStateSetup);

        g_vertexBuffer = device->CreateVertexBuffer(ResourceName("lineVB"), &g_vertices, (uint)sizeof(Vertex), ARRAY_SIZE(g_vertices), layoutSetup, true);
    }

    void Done(Device* device)
    {
        delete g_vertexBuffer;
        device->DestroyPipelineState(g_pipelineState);
    }

    void BeginView()
    {
        g_numVertices = g_numAttempted = 0;
    }

    void Queue3D(const glm::vec3& start, const glm::vec3& end)
    {
        Queue3D(start, end, glm::vec3(1, 0, 0));
    }

    void Queue3D(const glm::vec3& start, const glm::vec3& end, const glm::vec3& colour)
    {
        Vertex* vertexCur = &g_vertices[g_numVertices];
        Vertex* vertexEnd = &g_vertices[MaxVertices];

        if (vertexCur + 2 <= vertexEnd)
        {
            vertexCur[0].position = start;
            vertexCur[1].position = end;
            vertexCur[0].colour = vertexCur[1].colour = glm::vec4(colour, 1);
            g_numVertices += 2;
        }

        g_numAttempted += 2;
    }

    void RenderAll(Device* device)
    {
        ScopedDebugEvent scope(device, "Lines");

        if (g_numVertices)
        {
            Vertex* vertex = (Vertex*)device->Map(g_vertexBuffer);
            memcpy(vertex, &g_vertices[0], sizeof(Vertex) * g_numVertices);
            device->Unmap(g_vertexBuffer);

            device->SetPipelineState(g_pipelineState);
            device->SetVertexBuffer(g_vertexBuffer);
            device->SetObjectRenderData(ObjectRenderData());
            device->Draw((uint)g_numVertices, 0);

            if (g_numAttempted > MaxVertices)
                Log("DebugLine overflowed %d>%d\n", g_numAttempted, MaxVertices);
        }
    }
}