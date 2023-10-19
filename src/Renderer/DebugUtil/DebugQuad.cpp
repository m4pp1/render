#include "stdafx.h"
#include "Renderer/DebugUtil/DebugQuad.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Device.h"
#include "Renderer/Material/GenericMaterial.h"
#include "System/Log.h"
#include "Maths/MiscGLM.h"

namespace DebugQuad
{
    PipelineState* g_pipelineState;
    VertexBuffer* g_vertexBuffer;

    const size_t MaxQuads = 256;

    struct Quad
    {
        // set during Queue()
        Texture*        texture;
        int             layer;
        glm::matrix     matrix;
        void*           pushState;
        // PreRender() -> PostRender()
        Material*       material;
    } g_quads[MaxQuads];
    size_t g_numQuads = 0;
    size_t g_numAttempted = 0;

    void Init(Device* device)
    {
        // template material setup, so we can configure the [vert|frag]Setup
        GenericMaterialTextureSetup texSetup(GenericMaterialSlotID_Diffuse0);
        texSetup.Init("base/RandomNormal.jpg");
        GenericMaterialSetup matSetup;
        matSetup.m_name = "DebugQuad";
        matSetup.SetTexture(ShaderType_Frag, texSetup);

        VertexLayoutSetup layoutSetup;
        layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
        layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);

        ShaderCodeSetup vertSetup(ShaderType_Vert, "GenericVertex.hlsl", &matSetup.GetDefines(ShaderType_Vert));
        ShaderCodeSetup fragSetup(ShaderType_Frag, "GenericPixel.hlsl", &matSetup.GetDefines(ShaderType_Frag));
        vertSetup.AddDefine("NO_VIEW_PROJECTION_TRANSFORM", "1");

        PipelineStateSetup pipelineStateSetup(layoutSetup, vertSetup, fragSetup, DeviceTopology_TriStrip);
        g_pipelineState = device->CreatePipelineState(ResourceName("quadPipelne"), pipelineStateSetup);

        struct Vertex
        {
            glm::vec3   position;
            glm::vec2   uv;
        } vertices[] =
        {
            { { -1, -1, 0 },{ 0, 1 } },
            { { -1,  1, 0 },{ 0, 0 } },
            { {  1, -1, 0 },{ 1, 1 } },
            { {  1,  1, 0 },{ 1, 0 } },
        };
        g_vertexBuffer = device->CreateVertexBuffer(ResourceName("quadVB"), &vertices, (uint)sizeof(Vertex), ARRAY_SIZE(vertices), layoutSetup, false);
    }

    void Done(Device* device)
    {
        delete g_vertexBuffer;
        device->DestroyPipelineState(g_pipelineState);
        g_pipelineState = nullptr;
    }

    void BeginView()
    {
        g_numQuads = g_numAttempted = 0;
    }

    void Queue(Texture* texture, const glm::vec2& pos, const glm::vec2& size, int layer)
    {
        #if 1
        if (g_numQuads < MaxQuads)
        {
            Quad& quad = g_quads[g_numQuads++];

            glm::matrix matrix = glm::scale(glm::vec3(size, 0));
            matrix = glm::mul(matrix, glm::translate(glm::vec3(pos, 0)));
            quad.matrix = glm::mul(matrix, Device::Get()->GetPreRotateMatrix());
            quad.texture = texture;
            quad.layer = layer;
        }

        g_numAttempted++;
        #endif
    }

    void PreRender(Device* device)
    {
        for (int i = 0; i < g_numQuads; ++i)
        {
            Quad& quad = g_quads[i];

            // moved from BeginFrame(), which tbh is considerably more sane. that was stale data
            GenericMaterialTextureSetup texSetup(GenericMaterialSlotID_Diffuse0);
            texSetup.m_viewData.m_layerIndex = quad.layer;
            texSetup.m_viewData.m_mipIndex = 0;
            texSetup.m_viewData.m_flags |= TextureViewData::Flag_Force2D;
            texSetup.m_existingTexture = quad.texture;
            texSetup.m_sampler.m_interpolate = false;
            texSetup.m_sampler.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
            texSetup.m_sampler.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;
            GenericMaterialSetup matSetup;
            matSetup.m_name = "DebugQuad";
            matSetup.SetTexture(ShaderType_Frag, texSetup);
            quad.material = MaterialManager::Alloc(g_pipelineState, matSetup);
        }
    }

    void RenderAll(Device* device)
    {
        ScopedDebugEvent scope(device, "Quads");

        if (g_numQuads)
        {
            // note: ordering of these two is critical on dx
            // since SetVertexBuffer() will deref g_currVertexShader, which is set by SetPipelineState()
            device->SetPipelineState(g_pipelineState);
            device->SetVertexBuffer(g_vertexBuffer);

            for (int i = 0; i < g_numQuads; ++i)
            {
                const Quad& quad = g_quads[i];

                ObjectRenderData objectRenderData;
                objectRenderData.m_worldMatrix = quad.matrix; // this isn't a world matrix

                device->SetMaterial(quad.material);
                device->SetObjectRenderData(objectRenderData);

                device->Draw((uint)4, 0);
            }

            if (g_numAttempted > MaxQuads)
                Log("DebugLine overflowed %d>%d\n", g_numAttempted, MaxQuads);
        }
    }

    void PostRender(Device* device)
    {
        for (int i = 0; i < g_numQuads; ++i)
        {
            Quad& quad = g_quads[i];

            MaterialManager::Free(quad.material);
        }
    }
}