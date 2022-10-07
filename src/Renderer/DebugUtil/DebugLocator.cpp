#include "stdafx.h"
#include "Renderer/DebugUtil//DebugLocator.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Device.h"

namespace DebugLocator
{
    PipelineState* g_pipelineState;
    VertexBuffer* g_vertexBuffer;

    struct Vertex
    {
        glm::vec3   position;
        glm::vec4   colour;
    } g_vertices[] =
    {
        // red +x
        { glm::float3(0,0,0), glm::float4(1,0,0, 1) },
        { glm::float3(1,0,0), glm::float4(1,0,0, 1) },

        // green +y
        { glm::float3(0,0,0), glm::float4(0,1,0, 1) },
        { glm::float3(0,1,0), glm::float4(0,1,0, 1) },

        // blue +z
        { glm::float3(0,0,0), glm::float4(0,0,1, 1) },
        { glm::float3(0,0,1), glm::float4(0,0,1, 1) },
    };

    const size_t MaxLocators = 256;

    glm::matrix g_locators[MaxLocators];
    size_t g_numLocators = 0;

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
        g_pipelineState = device->CreatePipelineState(ResourceName("locators"), pipelineStateSetup);

        g_vertexBuffer = device->CreateVertexBuffer(ResourceName("locatorVB"), &g_vertices, (uint)sizeof(Vertex), ARRAY_SIZE(g_vertices), layoutSetup, false);
    }

    void Done(Device* device)
    {
        delete g_vertexBuffer;
        device->DestroyPipelineState(g_pipelineState);

        device = NULL;
    }

    void BeginView()
    {
        g_numLocators = 0;
    }

    void Queue(const glm::matrix& matrix)
    {
        glm::matrix* matrixCur = &g_locators[g_numLocators];
        glm::matrix* matrixEnd = &g_locators[MaxLocators];

        if (matrixCur < matrixEnd)
        {
            *matrixCur = matrix;
            g_numLocators++;
        }
        // else warning: overflowed
    }

    void RenderAll(Device* device)
    {
        // nb. if the lines were transformed, we could collapse this into a single draw call
        // this is only a debug feature so as a concession to RenderDoc noise, i've just grouped them
        ScopedDebugEvent scope(device, "Locators");

        device->SetPipelineState(g_pipelineState);
        device->SetVertexBuffer(g_vertexBuffer);

        for (glm::matrix* matrix = &g_locators[0]; matrix < &g_locators[g_numLocators]; ++matrix)
        {
            device->SetObjectRenderData(ObjectRenderData(*matrix));
            device->Draw(6, 0);
        }
    }
}