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

#ifdef VULKAN
// very naughty
#include "RenderAPI/Vulkan/Derived/VulkanTexture.h"
#endif

namespace DebugQuad
{
    PipelineState* g_pipelineState;
    VertexBuffer* g_vertexBuffer;

    const size_t MaxQuads = 256;

    struct Quad
    {
        Texture*        texture;
        glm::matrix     matrix;
        void*           pushState;
    } g_quads[MaxQuads];
    Material* g_material; // one will do for now
    size_t g_numQuads = 0;
    size_t g_numAttempted = 0;

    void Init(Device* device)
    {
        GenericMaterialTextureSetup texSetup(GenericMaterialSlotID_Diffuse0);
        texSetup.Init("RandomNormal.jpg");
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

        //g_material = MaterialManager::Alloc(g_pipelineState, matSetup);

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
        //MaterialManager::Free(g_material);
    }

    void BeginView()
    {
        g_numQuads = g_numAttempted = 0;
    }

    void Queue(Texture* texture, const glm::vec2& pos, const glm::vec2& size)
    {
        if (g_numQuads < MaxQuads)
        {
            Quad& quad = g_quads[g_numQuads++];

            glm::matrix matrix = glm::scale(glm::vec3(size, 0));
            matrix = glm::mul(matrix, glm::translate(glm::vec3(pos, 0)));
            quad.matrix = glm::mul(matrix, Device::Get()->GetPreRotateMatrix());
            quad.texture = texture;
        }

        g_numAttempted++;
    }
#ifdef VULKAN
    VkImageLayout oldLayout;
#endif
    void BeginFrame(Device* device)
    {
        /*for (int i = 0; i < g_numQuads; ++i)
        {
            Quad& quad = g_quads[i];

            //quad.pushState = device->PushChangeMaterialTexture(g_material, 0, quad.texture);

            GenericMaterialTextureSetup texSetup(GenericMaterialSlotID_Diffuse0);
            texSetup.m_existingTexture = quad.texture;
            GenericMaterialSetup matSetup;
            matSetup.m_name = "DebugQuad";
            matSetup.SetTexture(ShaderType_Frag, texSetup);

            g_material = MaterialManager::Alloc(g_pipelineState, matSetup);

            Log("BeginFrame: %s\n", quad.texture->GetName().c_str());
        }*/
    }

    void PreRender(Device* device)
    {
#ifdef VULKAN
        for (int i = 0; i < g_numQuads; ++i)
        {
            Quad& quad = g_quads[i];

            if (quad.texture->GetName() == "mainScene-velocity")
                printf("plap\n");

            // moved from BeginFrame(), which tbh is considerably more sane. that was stale data
            GenericMaterialTextureSetup texSetup(GenericMaterialSlotID_Diffuse0);
            texSetup.m_existingTexture = quad.texture;
            GenericMaterialSetup matSetup;
            matSetup.m_name = "DebugQuad";
            matSetup.SetTexture(ShaderType_Frag, texSetup);
            g_material = MaterialManager::Alloc(g_pipelineState, matSetup);

            //
            Log("PreRender: transitioning %s to RO\n", quad.texture->GetName().c_str());

            Image& image = (Image&)((VulkanTexture*)quad.texture)->GetCurrentSwapImage();
            Image::SubresourceState* subresourceState = image.GetSubresourceState(0, 0);
            oldLayout = subresourceState->m_imageLayout;
            image.TransitionImageLayout(
                gVulkan.m_currCommandBuffer->Get(),
                0, image.m_mipLevels,
                0, image.m_numLayers,
                image.m_format,
                subresourceState->m_imageLayout,
                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                VK_IMAGE_ASPECT_COLOR_BIT);
        }
#endif
    }

    void RenderAll(Device* device)
    {
        ScopedDebugEvent scope(device, "Quads");

        if (g_numQuads && g_material)
        {
            device->SetVertexBuffer(g_vertexBuffer);

            for (int i = 0; i < g_numQuads; ++i)
            {
                const Quad& quad = g_quads[i];

                ObjectRenderData objectRenderData;
                objectRenderData.m_worldMatrix = quad.matrix; // this isn't a world matrix

                device->SetObjectRenderData(objectRenderData);
                device->SetPipelineState(g_pipelineState);
                device->SetMaterial(g_material);

                Log("RenderAll: render %s\n", quad.texture->GetName().c_str());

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

            //device->PopChangeMaterialTexture(g_material, 0, quad.pushState);

#ifdef VULKAN
            Log("PostRender: render %s\n", quad.texture->GetName().c_str());

            if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED)
                continue;

            Image& image = (Image&)((VulkanTexture*)quad.texture)->GetCurrentSwapImage();
            Image::SubresourceState* subresourceState = image.GetSubresourceState(0, 0);
            image.TransitionImageLayout(
                gVulkan.m_currCommandBuffer->Get(),
                0, image.m_mipLevels,
                0, image.m_numLayers,
                image.m_format,
                subresourceState->m_imageLayout,
                oldLayout,
                VK_IMAGE_ASPECT_COLOR_BIT);
#endif

        }
    }

    void EndFrame(Device* device)
    {
        if (g_material)
            MaterialManager::Free(g_material);
    }
}