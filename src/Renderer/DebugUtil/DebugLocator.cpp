#include "stdafx.h"
#include "Renderer/DebugUtil//DebugLocator.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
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
        glm::vec3   position;
        glm::vec4   colour;
    } g_vertices[] =
    {
        { glm::float3(0,0,0), glm::float4(1,0,0, 1) },
        { glm::float3(1,0,0), glm::float4(1,0,0, 1) },

        { glm::float3(0,0,0), glm::float4(0,1,0, 1) },
        { glm::float3(0,1,0), glm::float4(0,1,0, 1) },

        { glm::float3(0,0,0), glm::float4(0,0,1, 1) },
        { glm::float3(0,0,1), glm::float4(0,0,1, 1) },
    };

    const size_t MaxLocators = 256;

    glm::matrix g_locators[MaxLocators];
    size_t g_numLocators = 0;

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
        g_pipelineState = device->CreatePipelineState(ResourceName("locators"), pipelineStateSetup);

        g_vertexBuffer = device->CreateVertexBuffer(ResourceName("locatorVB"), &g_vertices, (UINT)sizeof(Vertex), ARRAY_SIZE(g_vertices), layoutSetup, false);
    }

    void Done()
    {
        delete g_vertexBuffer;
        g_device->DestroyPipelineState(g_pipelineState);

        g_device = NULL;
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

    void RenderAll()
    {
        // nb. if the lines were transformed, we could collapese this into a single draw call
        // this is only a debug feature so as a concession to RenderDoc noise, i've just grouped them
        ScopedDebugEvent scope(g_device, "Locators");

        g_device->SetPipelineState(g_pipelineState);
        g_device->SetVertexBuffer(g_vertexBuffer);

        for (glm::matrix* matrix = &g_locators[0]; matrix < &g_locators[g_numLocators]; ++matrix)
        {
            g_device->SetObjectRenderData(ObjectRenderData(*matrix));
            g_device->Draw(6, 0);
        }
    }
}