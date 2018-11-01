#include "stdafx.h"
#include "Renderer/DebugUtil/Text.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "Renderer/Material/MaterialManager.h"
#include "RenderAPI/Base/Material/Material.h"
#include "Renderer/Material/GenericMaterial.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/Shader/VertexShader.h"
#include "RenderAPI/Base/Shader/PixelShader.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Buffer/VertexLayout.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/Buffer/IndexBuffer.h"
#include "RenderAPI/Base/State/BlendState.h"
#include "RenderAPI/Base/State/DepthStencilState.h"
#include "RenderAPI/Base/State/RasteriserState.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include <DirectXMath.h>

namespace Text
{
    const size_t MaxChars = 512;

    float g_textScale = 2.0f;
    float g_textDepth = 0.0f; // TODO: maybe get near z from camera?

    Material* g_material;
    Device* g_device;

    VertexShader* g_vertexShader;
    PixelShader* g_pixelShader;
    VertexBuffer* g_vertexBuffer;
    IndexBuffer* g_indexBuffer;

    static const size_t VerticesPerChar = 4;
    static const size_t MaxVertices = MaxChars * VerticesPerChar;

    static const size_t IndicesPerChar = 6; // 2 tris (dx11 doesn't support quad topology)
    static const size_t MaxIndices = MaxChars * IndicesPerChar;

    struct Vertex
    {
        DirectX::XMFLOAT3   position;
        DirectX::XMFLOAT2   texcoord;
        DirectX::XMFLOAT4   colour;
    } g_vertices[MaxVertices];
    size_t g_numVertices = 0;

    PipelineState* g_pipelineState;
    /*LEGACY:
    BlendState* g_blendState;
    DepthStencilState* g_depthStencilState;
    RasteriserState* g_rasteriserState;*/
    DirectX::XMMATRIX g_inverseViewMatrix;
    DirectX::XMMATRIX g_viewPerspMatrix;

    float g_2dCharW, g_2dCharH;

    void Init(Device* device)
    {
        g_device = device;

        float fontPixels = 16.0f;
        float displayCharsX = device->GetWidth()  / fontPixels;
        float displayCharsY = device->GetHeight() / fontPixels;
        g_2dCharW = 1.0f / displayCharsX;
        g_2dCharH = 1.0f / displayCharsY;

        // material
        MaterialSetup materialSetup;
        materialSetup.m_name = "text";

        MaterialTextureSetup textureSetup(MaterialSlotID_Diffuse0);
        textureSetup.Init("ibmcgafont.tga"); // thanks http://dwarffortresswiki.org/Tileset_repository#8.C3.978
        textureSetup.m_uvSource = MaterialSlotID_Diffuse0;
        textureSetup.m_sampler.m_interpolate = false;
        textureSetup.m_sampler.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
        textureSetup.m_sampler.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;

        materialSetup.SetTexture(textureSetup);
    
        g_material = MaterialManager::Alloc(materialSetup);
        assert(g_material);

        // vertices
        ShaderCodeSetup vertexSetup(ShaderType_Vertex, "SimpleVertex.hlsl");
        ShaderCodeSetup pixelSetup(ShaderType_Pixel, "SimplePixel.hlsl");

        vertexSetup.AddDefine("VERTEX_COLOURS", "1");
        pixelSetup.AddDefine("VERTEX_COLOURS", "1");

        vertexSetup.AddTextureDefines("DIFFUSE_TEXTURE", 0);
        pixelSetup.AddTextureDefines("DIFFUSE_TEXTURE", 0);

        vertexSetup.AddDefine("NO_WORLD_VIEW_PROJECTION_TRANSFORM", "1");

        std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertexSetup));
        std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(pixelSetup));

        VertexLayoutSetup layoutSetup;
        layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
        layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);
        layoutSetup.Add(VertexLayoutSetup::Semantic_Colour, 0, VertexLayoutSetup::Format_Float4);
        std::unique_ptr<VertexLayout> layout = std::unique_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertexShaderCode.get()));

        assert(layout->GetStructSize() == sizeof(Vertex));

        g_vertexShader = device->CreateVertexShader(vertexShaderCode.get());
        g_pixelShader = device->CreatePixelShader(pixelShaderCode.get());
        g_vertexBuffer = device->CreateVertexBuffer(ResourceName("textVB"), &g_vertices, (UINT)sizeof(Vertex), ARRAYSIZE(g_vertices), layout.get(), true);

        {
            UINT32 indices[MaxIndices], *ind = &indices[0];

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

        BlendStateSetup blendStateSetup;
        blendStateSetup.AlphaBlend = TRUE;
        /*g_blendState = device->CreateBlendState(ResourceName("textBS"), blendStateSetup);*/

        DepthStencilStateSetup dsStateSetup;
        dsStateSetup.m_depthTest = dsStateSetup.m_depthWrite = false;
        /*g_depthStencilState = device->CreateDepthStencilState(ResourceName("textDSS"), dsStateSetup);*/

        RasteriserStateSetup rasteriserStateSetup;
        //rasteriserStateSetup.m_cullMode = CullMode_None; // TODO: fixme - this shouldn't be necessary. 'second tri' order is wrong somehow
        /*g_rasteriserState = device->CreateRasteriserState(ResourceName("textRS"), rasteriserStateSetup);*/
        g_pipelineState = device->CreatePipelineState(
            materialSetup.m_name,
            vertexShaderCode.get(),
            pixelShaderCode.get(),
            NULL,
            layout.get(),
            Device::Topology_TriList,
            rasteriserStateSetup,
            dsStateSetup,
            blendStateSetup);
    }

    void Done()
    {
        /*delete g_rasteriserState;
        delete g_depthStencilState;
        delete g_blendState;*/delete g_pipelineState;

        MaterialManager::Free(g_material);

        delete g_indexBuffer;
        delete g_vertexBuffer;
        delete g_vertexShader;
        delete g_pixelShader;

        g_device = NULL;
    }

    void BeginFrame()
    {
        g_numVertices = 0;
    }

    void SetViewMatrix(const DirectX::XMMATRIX& viewMatrix, const DirectX::XMMATRIX& perspMatrix)
    {
        g_viewPerspMatrix = DirectX::XMMatrixMultiply(viewMatrix, perspMatrix);

        g_inverseViewMatrix = DirectX::XMMatrixInverse(NULL, viewMatrix);
        g_inverseViewMatrix.r[3] = DirectX::XMLoadFloat4(&DirectX::XMFLOAT4(0, 0, 0, 1));
    }

    void Render(const char* text, DirectX::XMVECTOR pos, DirectX::XMFLOAT4 colour, float charW, float charH, DirectX::XMMATRIX characterMatrix)
    {
        Vertex* curVertex = &g_vertices[g_numVertices];
        Vertex* endVertex = &g_vertices[MaxVertices];
        const size_t textNumVertices = strlen(text) * VerticesPerChar;

        if (curVertex + textNumVertices <= endVertex)
        {

            const char* textStart = text;
            for (; *text; ++text, curVertex += VerticesPerChar)
            {
                // slow :(
                unsigned char c = *(unsigned char*)text;

                float umin = (c % 16) / 16.0f;
                float vmin = (c / 16) / 16.0f;
                float umax = umin + (1 / 16.0f);
                float vmax = vmin + (1 / 16.0f);

                curVertex[0].position = DirectX::XMFLOAT3(0, 0, 0);
                curVertex[1].position = DirectX::XMFLOAT3(0 + charW, 0, 0);
                curVertex[2].position = DirectX::XMFLOAT3(0, 0 + charH, 0);
                curVertex[3].position = DirectX::XMFLOAT3(0 + charW, 0 + charH, 0);

                for (unsigned int i = 0; i < 4; ++i)
                {
                    curVertex[i].position.x += (text - textStart) * charW;

                    DirectX::XMVECTOR posVec = DirectX::XMLoadFloat3(&curVertex[i].position);
                    posVec = DirectX::XMVector3TransformCoord(posVec, characterMatrix);
                    DirectX::XMStoreFloat3(&curVertex[i].position, posVec);
                }

                // vmax/min usage flipped due to upside down texture
                curVertex[0].texcoord = DirectX::XMFLOAT2(umin, vmax);
                curVertex[1].texcoord = DirectX::XMFLOAT2(umax, vmax);
                curVertex[2].texcoord = DirectX::XMFLOAT2(umin, vmin);
                curVertex[3].texcoord = DirectX::XMFLOAT2(umax, vmin);

                curVertex[0].colour = curVertex[1].colour = curVertex[2].colour = curVertex[3].colour = colour;

                g_numVertices += VerticesPerChar;
            }
        }
    }

    void Render2D(const char* text, DirectX::XMVECTOR pos, DirectX::XMFLOAT4 colour)
    {
        DirectX::XMMATRIX matrix = DirectX::XMMatrixTranslationFromVector(pos);

        Render(text, pos, colour, g_2dCharW, g_2dCharH, matrix);
    }

    void Render3D(const char* text, DirectX::XMVECTOR pos, DirectX::XMFLOAT4 colour)
    {
        DirectX::XMMATRIX matrix = g_inverseViewMatrix;
        matrix.r[3] = pos;

        assertm(DirectX::XMVectorGetW(pos) != 0, "text with .w==0 will not be visible");

        matrix = DirectX::XMMatrixMultiply(matrix, g_viewPerspMatrix);

        Render(text, DirectX::g_XMZero, colour, g_textScale, g_textScale, matrix);
    }

    void RenderAll()
    {
        ScopedDebugEvent scope(g_device, "Text");

        /*g_device->PushBlendState(g_blendState);
        g_device->PushDepthStencilState(g_depthStencilState, 0);
        g_device->PushRasteriserState(g_rasteriserState);*/g_device->SetPipelineState(g_pipelineState);

        g_device->SetObjectRenderData(ObjectRenderData());
        g_device->SetMaterial(g_material);
        g_device->SetTopology(Device::Topology_TriList);

        /*g_device->SetVertexShader(g_vertexShader);
        g_device->SetPixelShader(g_pixelShader);*/
        g_device->SetVertexBuffer(g_vertexBuffer);
        g_device->SetIndexBuffer(g_indexBuffer);

        Vertex* vertex = (Vertex*)g_device->Map(g_vertexBuffer);
        memcpy(vertex, g_vertices, g_numVertices * sizeof(Vertex));
        g_device->Unmap(g_vertexBuffer);

        size_t numIndices = (g_numVertices / VerticesPerChar) * IndicesPerChar;
        g_device->DrawIndexed((UINT)numIndices, 0, 0);

        /*g_device->PopRasteriserState();
        g_device->PopDepthStencilState();
        g_device->PopBlendState();*/
    }
}