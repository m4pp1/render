#include "stdafx.h"
#include "Text.h"
#include "Device.h"
#include "Shader/ShaderCode.h"
#include "Shader/VertexShader.h"
#include "Shader/PixelShader.h"
#include "Buffer/VertexBuffer.h"
#include "Buffer/VertexLayout.h"
#include "Buffer/VertexLayoutSetup.h"
#include "Buffer/IndexBuffer.h"
#include "Material/MaterialSetup.h"
#include "Material/MaterialManager.h"
#include "Material/Material.h"
#include "State/BlendState.h"
#include "State/DepthStencilState.h"
#include "State/RasteriserState.h"

namespace Text
{
    const size_t MaxChars = 512;

    float g_textScale = 2.0f;
    float g_textDepth = 0.0f; // TODO: maybe get near z from camera?

    Material* g_material;
    Device* g_device;

    enum TextShaderID
    {
        TextShaderID_2D,
        TextShaderID_3D,

        num_TextShaderID
    };

    struct TextShader
    {
        VertexShader* vertexShader;
        PixelShader* pixelShader;
        VertexBuffer* vertexBuffer;
        IndexBuffer* indexBuffer;

        static const size_t VerticesPerChar = 4;
        static const size_t MaxVertices = MaxChars * VerticesPerChar;

        static const size_t IndicesPerChar = 6; // 2 tris (dx11 doesn't support quad topology)
        static const size_t MaxIndices = MaxChars * IndicesPerChar;

        struct Vertex
        {
            DirectX::XMFLOAT3   position;
            DirectX::XMFLOAT2   texcoord;
            DirectX::XMFLOAT4   colour;
        } vertices[MaxVertices];
        size_t numVertices = 0;

    } g_textShader[num_TextShaderID];

    BlendState* g_blendState;
    DepthStencilState* g_depthStencilState;
    RasteriserState* g_rasteriserState;
    DirectX::XMMATRIX g_inverseViewMatrix, g_viewMatrix, g_perspMatrix;

    float g_2dCharW, g_2dCharH;

    void Init(Device* device)
    {
        g_device = device;

        float fontPixels = 16.0f;
        float displayCharsX = device->GetWidth()  / fontPixels;
        float displayCharsY = device->GetHeight() / fontPixels;
        g_2dCharW = 1.0f / displayCharsX;
        g_2dCharH = 1.0f / displayCharsY;

        MaterialSetup materialSetup;
        materialSetup.m_name = "text";

        g_material = MaterialManager::Alloc(materialSetup);
        assert(g_material);

        TextureSetup textureSetup;
        textureSetup.m_path = "ibmcgafont.tga"; // thanks http://dwarffortresswiki.org/Tileset_repository#8.C3.978
        textureSetup.m_sampler.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
        textureSetup.m_sampler.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;

        g_material->SetMaterialSlotData(MaterialSlotID_Diffuse0, textureSetup);
    
        for(size_t i = 0; i < num_TextShaderID; ++i)
        {
            ShaderCodeSetup vertexSetup(ShaderType_Vertex, "SimpleVertex.hlsl");
            ShaderCodeSetup pixelSetup(ShaderType_Pixel, "SimplePixel.hlsl");

            vertexSetup.AddDefine("VERTEX_COLOURS", "1");
            pixelSetup.AddDefine("VERTEX_COLOURS", "1");

            vertexSetup.AddTextureDefines("DIFFUSE_TEXTURE", 0);
            pixelSetup.AddTextureDefines("DIFFUSE_TEXTURE", 0);

            //if (i == TextShaderID_2D)
                vertexSetup.AddDefine("NO_WORLD_VIEW_PROJECTION_TRANSFORM", "1");

            std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertexSetup));
            std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(pixelSetup));

            VertexLayoutSetup layoutSetup;
            layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
            layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);
            layoutSetup.Add(VertexLayoutSetup::Semantic_Colour, 0, VertexLayoutSetup::Format_Float4);
            std::unique_ptr<VertexLayout> layout = std::unique_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertexShaderCode.get()));

            assert(layout->GetStructSize() == sizeof(TextShader::Vertex));

            g_textShader[i].vertexShader = device->CreateVertexShader(vertexShaderCode.get());
            g_textShader[i].pixelShader = device->CreatePixelShader(pixelShaderCode.get());
            g_textShader[i].vertexBuffer = device->CreateVertexBuffer(ResourceName("textVB"), &g_textShader[i].vertices, (UINT)sizeof(TextShader::Vertex), ARRAYSIZE(g_textShader[i].vertices), layout.get(), true);

            {
                UINT32 indices[TextShader::MaxIndices], *ind = &indices[0];

                // 01
                // 23
                for (unsigned int quad = 0; quad < TextShader::MaxVertices; quad += 4)
                {
                    // first tri: 012
                    *ind++ = quad;
                    *ind++ = (quad + 1);
                    *ind++ = (quad + 2);
                    // second tri: 123
                    *ind++ = (quad + 1);
                    *ind++ = (quad + 2);
                    *ind++ = (quad + 3);
                }

                g_textShader[i].indexBuffer = device->CreateIndexBuffer(ResourceName("textIB"), &indices, TextShader::MaxIndices);
            }
        }

        BlendStateSetup blendStateSetup;
        blendStateSetup.AlphaBlend = TRUE;
        g_blendState = device->CreateBlendState(ResourceName("textBS"), blendStateSetup);

        DepthStencilStateSetup dsStateSetup;
        dsStateSetup.m_depthTest = dsStateSetup.m_depthWrite = false;
        g_depthStencilState = device->CreateDepthStencilState(ResourceName("textDSS"), dsStateSetup);

        RasteriserStateSetup rasteriserStateSetup;
        rasteriserStateSetup.m_cullMode = CullMode_None; // TODO: fixme - this shouldn't be necessary
        g_rasteriserState = device->CreateRasteriserState(ResourceName("textRS"), rasteriserStateSetup);
    }

    void Done()
    {
        delete g_rasteriserState;
        delete g_depthStencilState;
        delete g_blendState;

        MaterialManager::Free(g_material);

        for (size_t i = 0; i < num_TextShaderID; ++i)
        {
            delete g_textShader[i].indexBuffer;
            delete g_textShader[i].vertexBuffer;
            delete g_textShader[i].vertexShader;
            delete g_textShader[i].pixelShader;
        }

        g_device = NULL;
    }

    void BeginFrame()
    {
        for (size_t i = 0; i < num_TextShaderID; ++i)
            g_textShader[i].numVertices = 0;
    }

    void SetViewMatrix(const DirectX::XMMATRIX& viewMatrix, const DirectX::XMMATRIX& perspMatrix)
    {
        g_viewMatrix = viewMatrix;
        g_perspMatrix = perspMatrix;

        g_inverseViewMatrix = DirectX::XMMatrixInverse(NULL, viewMatrix);
        g_inverseViewMatrix.r[3] = DirectX::XMLoadFloat4(&DirectX::XMFLOAT4(0, 0, 0, 1));
    }

    void Render(const char* text, DirectX::XMVECTOR pos, DirectX::XMFLOAT4 colour, TextShader& textShader, float charW, float charH, DirectX::XMMATRIX characterMatrix)
    {
        #ifdef DEBUG_USE_EVENT_MARKERS
        std::string eventText("text:");
        eventText.append(text);
        ScopedDebugEvent scope(g_device, eventText.c_str());
        #endif

        TextShader::Vertex* curVertex = &textShader.vertices[textShader.numVertices];
        TextShader::Vertex* endVertex = &textShader.vertices[TextShader::MaxVertices];
        const size_t textNumVertices = strlen(text) * TextShader::VerticesPerChar;

        if (curVertex + textNumVertices <= endVertex)
        {

            const char* textStart = text;
            for (; *text; ++text, curVertex += TextShader::VerticesPerChar)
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

                textShader.numVertices += TextShader::VerticesPerChar;
            }
        }
    }

    void Render2D(const char* text, DirectX::XMVECTOR pos, DirectX::XMFLOAT4 colour)
    {
        DirectX::XMMATRIX matrix = DirectX::XMMatrixTranslationFromVector(pos);

        Render(text, pos, colour, g_textShader[TextShaderID_2D], g_2dCharW, g_2dCharH, matrix);
    }

    void Render3D(const char* text, DirectX::XMVECTOR pos, DirectX::XMFLOAT4 colour)
    {
        DirectX::XMMATRIX matrix = g_inverseViewMatrix;
        matrix.r[3] = pos;

        matrix = DirectX::XMMatrixMultiply(matrix, g_viewMatrix);
        matrix = DirectX::XMMatrixMultiply(matrix, g_perspMatrix);

        Render(text, DirectX::g_XMZero, colour, g_textShader[TextShaderID_3D], g_textScale, g_textScale, matrix);
    }

    void RenderAll()
    {
        g_device->PushBlendState(g_blendState);
        g_device->PushDepthStencilState(g_depthStencilState);
        g_device->PushRasteriserState(g_rasteriserState);

        g_device->SetPerObjectConstants(DirectX::XMMatrixIdentity());
        g_device->SetMaterial(g_material);
        g_device->SetTopology(Device::Topology_TriList);

        for (size_t i = 0; i < num_TextShaderID; ++i)
        {
            TextShader& textShader = g_textShader[i];

            g_device->SetVertexShader(textShader.vertexShader);
            g_device->SetPixelShader(textShader.pixelShader);
            g_device->SetVertexBuffer(textShader.vertexBuffer);
            g_device->SetIndexBuffer(textShader.indexBuffer);

            TextShader::Vertex* vertex = (TextShader::Vertex*)g_device->Map(textShader.vertexBuffer);
            memcpy(vertex, textShader.vertices, textShader.numVertices * sizeof(TextShader::Vertex));
            g_device->Unmap(textShader.vertexBuffer);

            size_t numIndices = (textShader.numVertices / TextShader::VerticesPerChar) * TextShader::IndicesPerChar;
            g_device->DrawIndexed((UINT)numIndices, 0, 0);
        }

        g_device->PopRasteriserState();
        g_device->PopDepthStencilState();
        g_device->PopBlendState();
    }
}