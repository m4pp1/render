#include "stdafx.h"
#include "Text.h"
#include "Device.h"
#include "Shader/ShaderCode.h"
#include "Shader/VertexShader.h"
#include "Shader/PixelShader.h"
#include "Buffer/VertexBuffer.h"
#include "Buffer/VertexLayout.h"
#include "Buffer/VertexLayoutSetup.h"
#include "Material/MaterialSetup.h"
#include "Material/MaterialManager.h"
#include "Material/Material.h"
#include "State/BlendState.h"
#include "State/DepthStencilState.h"
#include "State/RasteriserState.h"

namespace Text
{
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
    } g_textShader[num_TextShaderID];

    BlendState* g_blendState;
    DepthStencilState* g_depthStencilState;
    RasteriserState* g_rasteriserState;
    DirectX::XMMATRIX g_inverseViewMatrix;

    float g_2dCharW, g_2dCharH;

    struct Vertex
    {
        DirectX::XMFLOAT3   position;
        DirectX::XMFLOAT2   texcoord;
        DirectX::XMFLOAT4   colour;
    } g_vertices[] =
    {
        { DirectX::XMFLOAT3(0,0,g_textDepth), DirectX::XMFLOAT2(0,0), DirectX::XMFLOAT4(1,1,1,1) },
        { DirectX::XMFLOAT3(1,0,g_textDepth), DirectX::XMFLOAT2(1,0), DirectX::XMFLOAT4(1,1,1,1) },
        { DirectX::XMFLOAT3(0,1,g_textDepth), DirectX::XMFLOAT2(0,1), DirectX::XMFLOAT4(1,1,1,1) },
        { DirectX::XMFLOAT3(1,1,g_textDepth), DirectX::XMFLOAT2(1,1), DirectX::XMFLOAT4(1,1,1,1) },
    };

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

            if (i == TextShaderID_2D)
                vertexSetup.AddDefine("NO_WORLD_VIEW_PROJECTION_TRANSFORM", "1");

            std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertexSetup));
            std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(pixelSetup));

            VertexLayoutSetup layoutSetup;
            layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
            layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);
            layoutSetup.Add(VertexLayoutSetup::Semantic_Colour, 0, VertexLayoutSetup::Format_Float4);
            std::unique_ptr<VertexLayout> layout = std::unique_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertexShaderCode.get()));

            assert(layout->GetStructSize() == sizeof(Vertex));

            g_textShader[i].vertexShader = device->CreateVertexShader(vertexShaderCode.get());
            g_textShader[i].pixelShader = device->CreatePixelShader(pixelShaderCode.get());
            g_textShader[i].vertexBuffer = device->CreateVertexBuffer(ResourceName("textVB"), &g_vertices, (UINT)sizeof(Vertex), ARRAYSIZE(g_vertices), layout.get(), true);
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
            delete g_textShader[i].vertexBuffer;
            delete g_textShader[i].vertexShader;
            delete g_textShader[i].pixelShader;
        }

        g_device = NULL;
    }

    void SetViewMatrix(const DirectX::XMMATRIX& viewMatrix)
    {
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

        g_device->SetVertexShader(textShader.vertexShader);
        g_device->SetPixelShader(textShader.pixelShader);
        g_device->SetVertexBuffer(textShader.vertexBuffer);
        g_device->SetMaterial(g_material);
        g_device->SetTopology(Device::Topology_TriStrip);

        g_device->PushBlendState(g_blendState);
        g_device->PushDepthStencilState(g_depthStencilState);
        g_device->PushRasteriserState(g_rasteriserState);

        const char* textStart = text;
        for (;*text; ++text)
        {
            // this is horribly inefficient, but very usable
            // not intended for production use in this state
            unsigned char c = *(unsigned char*)text;

            float umin = (c % 16) / 16.0f;
            float vmin = (c / 16) / 16.0f;
            float umax = umin + (1 / 16.0f);
            float vmax = vmin + (1 / 16.0f);

            Vertex* vertex = (Vertex*)g_device->Map(textShader.vertexBuffer);

            vertex[0].position = DirectX::XMFLOAT3(0, 0, 0);
            vertex[1].position = DirectX::XMFLOAT3(0 + charW, 0, 0);
            vertex[2].position = DirectX::XMFLOAT3(0, 0 + charH, 0);
            vertex[3].position = DirectX::XMFLOAT3(0 + charW, 0 + charH, 0);

            for (unsigned int i = 0; i < 4; ++i)
            {
                vertex[i].position.x += (text - textStart) * charW;

                DirectX::XMVECTOR posVec = DirectX::XMLoadFloat3(&vertex[i].position);
                posVec = DirectX::XMVector3Transform(posVec, characterMatrix);
                DirectX::XMStoreFloat3(&vertex[i].position, posVec);
            }
            
            // vmax/min usage flipped due to upside down texture
            vertex[0].texcoord = DirectX::XMFLOAT2(umin, vmax);
            vertex[1].texcoord = DirectX::XMFLOAT2(umax, vmax);
            vertex[2].texcoord = DirectX::XMFLOAT2(umin, vmin);
            vertex[3].texcoord = DirectX::XMFLOAT2(umax, vmin);

            vertex[0].colour = vertex[1].colour = vertex[2].colour = vertex[3].colour = colour;

            g_device->Unmap(textShader.vertexBuffer);

            g_device->Draw(4, 0);
        }
 
        g_device->PopRasteriserState();
        g_device->PopDepthStencilState();
        g_device->PopBlendState();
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

        g_device->SetPerObjectConstants(DirectX::XMMatrixIdentity());
        Render(text, DirectX::g_XMZero, colour, g_textShader[TextShaderID_3D], g_textScale, g_textScale, matrix);
    }
}