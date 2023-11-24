#include "stdafx.h"
#include "Renderer/DebugUtil/DebugText.h"
#include "Renderer/Material/GenericMaterial.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/Buffer/IndexBuffer.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Device.h"
#include "Maths/MiscGLM.h"
#include "System/Log.h"

namespace DebugText
{
    const size_t MaxChars = 2048;

    float g_textScale = 2.0f;
    float g_textDepth = 0.0f; // TODO: maybe get near z from camera?

    Material* g_material;

    VertexBuffer* g_vertexBuffer;
    IndexBuffer* g_indexBuffer;

    static const size_t VerticesPerChar = 4;
    static const size_t MaxVertices = MaxChars * VerticesPerChar;

    static const size_t IndicesPerChar = 6; // 2 tris (dx11 doesn't support quad topology)
    static const size_t MaxIndices = MaxChars * IndicesPerChar;

    struct Vertex
    {
        glm::vec3   position;
        glm::vec2   texcoord;
        glm::vec4   colour;
    } g_vertices[MaxVertices];
    size_t g_numVertices = 0;
    bool g_flooded = false;

    PipelineState* g_pipelineState;
    glm::matrix g_inverseViewMatrix;
    glm::matrix g_viewPerspMatrix;

    float g_2dCharW, g_2dCharH;

    void Init(Device* device)
    {
        // material setup
        GenericMaterialSetup materialSetup;
        materialSetup.m_name = "text";

        GenericMaterialTextureSetup textureSetup(GenericMaterialSlotID_Diffuse0);
        #if 0
        textureSetup.Init("ibmcgafont.tga"); // thanks http://dwarffortresswiki.org/Tileset_repository#8.C3.978
        #elif 1
        textureSetup.Init("base/mappy.bmp");
        #else
        textureSetup.Init("base/font_fixed.png"); // see font_fixed.txt for attribution
        #endif
        textureSetup.m_uvChannel = 0;
        textureSetup.m_sampler.m_interpolate = false;
        textureSetup.m_sampler.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
        textureSetup.m_sampler.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;

        materialSetup.SetTexture(ShaderType_Frag, textureSetup);
    
        // vertices
        ShaderCodeSetup vertSetup(ShaderType_Vert, "GenericVertex.hlsl", &materialSetup.GetDefines(ShaderType_Vert));
        ShaderCodeSetup fragSetup(ShaderType_Frag, "GenericPixel.hlsl",  &materialSetup.GetDefines(ShaderType_Frag));

        vertSetup.AddDefine("VERTEX_COLOURS", "1");
        fragSetup.AddDefine("VERTEX_COLOURS", "1");

        vertSetup.AddDefine("NO_WORLD_VIEW_PROJECTION_TRANSFORM", "1");

        fragSetup.AddDefine("SWIZZLE_R_AS_R", "1"); // made mappy.bmp a bit easier to edit, ideally we would support swizzles

        VertexLayoutSetup layoutSetup;
        layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
        layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);
        layoutSetup.Add(VertexLayoutSetup::Semantic_Colour, 0, VertexLayoutSetup::Format_Float4);

        g_vertexBuffer = device->CreateVertexBuffer(ResourceName("textVB"), &g_vertices, (uint)sizeof(Vertex), ARRAY_SIZE(g_vertices), layoutSetup, true);

        {
            u32 indices[MaxIndices], *ind = &indices[0];

            // 01
            // 23
            for (unsigned int quad = 0; quad < MaxVertices; quad += 4)
            {
                // first tri: 012
                *ind++ = quad;
                *ind++ = (quad + 1);
                *ind++ = (quad + 2);
                // second tri: 123
                *ind++ = (quad + 1);
                *ind++ = (quad + 3);
                *ind++ = (quad + 2);
            }

            g_indexBuffer = device->CreateIndexBuffer(ResourceName("textIB"), &indices, MaxIndices);
        }

        // pipeline
        PipelineStateSetup pipelineStateSetup(layoutSetup, vertSetup, fragSetup, DeviceTopology_TriList);

        pipelineStateSetup.m_defaultBlend.m_blendMode = BlendMode_Alpha;
        pipelineStateSetup.m_depthStencil.m_depthTest = false;
        pipelineStateSetup.m_depthStencil.m_depthWrite = false;

        g_pipelineState = device->CreatePipelineState(materialSetup.m_name, pipelineStateSetup);

        //
        g_material = MaterialManager::Alloc(g_pipelineState, materialSetup);
        assert(g_material);

        //
        RecalculateFontSize(device);
    }

    void RecalculateFontSize(Device* device)
    {
        float fontPixels = 16.0f;
        float displayCharsX = device->GetUnscaledWidth()  / fontPixels;
        float displayCharsY = device->GetUnscaledHeight() / fontPixels;
        #ifdef ANDROID // TODO: this is actually breaking text on RHS of screen, but it'll do for now
        // TODO: some way of querying DPI
        {
            // at 1, we are assuming text is 16 pixels across
            // phone pixels are very small
            float fontscale = 3.0f;
            displayCharsX /= fontscale;
            displayCharsY /= fontscale;
        }
        #endif

        g_2dCharW = 1.0f / displayCharsX;
        g_2dCharH = 1.0f / displayCharsY;
    }

    const float GetFontHeight()
    {
        return g_2dCharH;
    }

    void Done(Device* device)
    {
        device->DestroyPipelineState(g_pipelineState);

        MaterialManager::Free(g_material);

        delete g_indexBuffer;
        delete g_vertexBuffer;
    }

    void BeginView()
    {
        g_numVertices = 0;
        g_flooded = false;
    }

    void SetViewMatrix(const glm::matrix& viewMatrix, const glm::matrix& perspMatrix)
    {
        g_viewPerspMatrix = glm::mul(viewMatrix, perspMatrix);

        g_inverseViewMatrix = glm::inverse(viewMatrix);
        g_inverseViewMatrix[3] = glm::vec4(0, 0, 0, 1);
    }

    void Render(const char* text, glm::vec3 pos, glm::vec4 colour, float charW, float charH, const glm::matrix& characterMatrix)
    {
        Vertex* curVertex = &g_vertices[g_numVertices];
        Vertex* endVertex = &g_vertices[MaxVertices];
        const size_t textNumVertices = strlen(text) * VerticesPerChar;

        if (curVertex + textNumVertices <= endVertex)
        {
            float x = 0, y = 0;

            const char* textStart = text;
            for (; *text; ++text)
            {
                // slow :(
                unsigned char c = *(unsigned char*)text;

                if (c == '\n')
                {
                    y -= charH;
                    x = 0;
                    continue;
                }

                float umin = (c % 16) / 16.0f;
                float vmin = (c / 16) / 16.0f;
                float umax = umin + (1 / 16.0f);
                float vmax = vmin + (1 / 16.0f);

                // +ve y is up, supplied position is baseline123
                curVertex[0].position = glm::vec3(0, 0 + charH, 0);
                curVertex[1].position = glm::vec3(0 + charW, 0 + charH, 0);
                curVertex[2].position = glm::vec3(0, 0, 0);
                curVertex[3].position = glm::vec3(0 + charW, 0, 0);

                for (unsigned int i = 0; i < 4; ++i)
                {
                    curVertex[i].position.x += x;
                    curVertex[i].position.y += y;

                    curVertex[i].position = glm::transformCoord(curVertex[i].position, characterMatrix);
                }

                curVertex[0].texcoord = glm::vec2(umin, vmin);
                curVertex[1].texcoord = glm::vec2(umax, vmin);
                curVertex[2].texcoord = glm::vec2(umin, vmax);
                curVertex[3].texcoord = glm::vec2(umax, vmax);

                curVertex[0].colour = curVertex[1].colour = curVertex[2].colour = curVertex[3].colour = colour;

                g_numVertices += VerticesPerChar;
                curVertex += VerticesPerChar;
                x += charW;
            }
        }
        else
            g_flooded = true;
    }

    void Queue2D(const char* text, const glm::vec3& pos, glm::vec4 colour, Align align)
    {
        glm::vec3 modifiedPos(pos);
        if (align == Align_Right)
            modifiedPos.x -= (float)strlen(text) * g_2dCharW;

        glm::matrix matrix = glm::translate(modifiedPos);
        matrix = glm::mul(matrix, Device::Get()->GetPreRotateMatrix());

        Render(text, modifiedPos, colour, g_2dCharW, g_2dCharH, matrix);
    }

    void Queue3D(const char* text, const glm::vec3& pos, glm::vec4 colour, float scale)
    {
        assert(g_inverseViewMatrix[3].w); // implies our SetViewMatrix() wasn't called (for this view?)

        glm::matrix matrix = g_inverseViewMatrix;
        matrix[3] = glm::vec4(pos, 1);

        matrix = glm::mul(matrix, g_viewPerspMatrix); // note: includes perspective matrix, so we'll need to use glm::transformCoord()
        matrix = glm::mul(matrix, Device::Get()->GetPreRotateMatrix());

        
        #if 1
        // hack: i can't think of a good way round this
        // - if the viewer and the text are at the same position, then !out4.w which means we divide by 0 and .xyz become INF
        //   - which trips the .w != 0 assert inside glm::transfromCoord() 
        //   - we also fails on AssertVectorsMatch(), incidentally dx produces the same junk, but the float compare fails
        // - a <= check is obviously reasonble for 'behind' and 'same'
        // - but we obviously can't call transformCoord() to check first as that will also assert
        // - this could of course happen for individual characters, but it's less likely
        {
            glm::vec4 pos4(pos, 1.0f), out4;
            glm::Transform(matrix, pos4, out4);
            if (out4.w <= 0)
                return;
        }
        #endif

        Render(text, glm::zero<glm::vec3>(), colour, g_textScale * scale, g_textScale * scale, matrix);
    }

    void RenderAll(Device* device)
    {
        ScopedDebugEvent scope(device, "Text");

        device->SetPipelineState(g_pipelineState);

        device->SetMaterial(g_material);
        device->SetObjectRenderData(ObjectRenderData());

        device->SetVertexBuffer(g_vertexBuffer);
        device->SetIndexBuffer(g_indexBuffer);

        Vertex* vertex = (Vertex*)device->Map(g_vertexBuffer);
        memcpy(vertex, g_vertices, g_numVertices * sizeof(Vertex));
        device->Unmap(g_vertexBuffer);

        size_t numIndices = (g_numVertices / VerticesPerChar) * IndicesPerChar;
        device->DrawIndexed((uint)numIndices, 0, 0);

        if (g_flooded)
            Log("DebugText::RenderAll(): flooded\n");
    }
}