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
#include "State/BlendState.h"

extern DirectX::XMMATRIX g_cameraRotate; // TODO: clean this up

namespace Text
{
    float g_textScale = 2.0f;
    float g_textDepth = 0.1f; // TODO: maybe get near z from camera?

    Material* g_material;
    Device* g_device;
    ShaderCode* g_vertexShaderCode;
    ShaderCode* g_pixelShaderCode;
    VertexShader* g_vertexShader;
    PixelShader* g_pixelShader;
    VertexLayout* g_layout;
    VertexBuffer* g_vertexBuffer;
    BlendState* g_blendState;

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

        TextureSetup textureSetup;
        textureSetup.m_path = "ibmcgafont.tga"; // thanks http://dwarffortresswiki.org/Tileset_repository#8.C3.978
        textureSetup.m_sampler.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
        textureSetup.m_sampler.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;

        MaterialSetup materialSetup;
        materialSetup.m_name = "text";
        materialSetup.m_texture.push_back(textureSetup);

        g_material = MaterialManager::Load(materialSetup);
        assert(g_material);
    
        ShaderCodeSetup vertexSetup(ShaderType_Vertex, L"SimpleVertex.hlsl");
        ShaderCodeSetup pixelSetup(ShaderType_Pixel, L"SimplePixel.hlsl");

        vertexSetup.AddDefine("VERTEX_COLOURS", "1");
        pixelSetup.AddDefine("VERTEX_COLOURS", "1");

        vertexSetup.AddDefine("DIFFUSE_TEXTURE", "1");
        pixelSetup.AddDefine("DIFFUSE_TEXTURE", "1");

        g_vertexShaderCode = device->Compile(vertexSetup);
        g_pixelShaderCode = device->Compile(pixelSetup);

        VertexLayoutSetup layoutSetup;
        layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
        layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);
        layoutSetup.Add(VertexLayoutSetup::Semantic_Colour, 0, VertexLayoutSetup::Format_Float4);
        g_layout = device->CreateLayout(layoutSetup, g_vertexShaderCode);

        assert(g_layout->GetStructSize() == sizeof(Vertex));

        g_vertexShader = device->CreateVertexShader(g_vertexShaderCode);
        g_pixelShader = device->CreatePixelShader(g_pixelShaderCode);

        g_vertexBuffer = device->CreateVertexBuffer(&g_vertices, (UINT)sizeof(Vertex), ARRAYSIZE(g_vertices), g_layout, true);

        BlendStateSetup blendStateSetup;
        blendStateSetup.AlphaBlend = TRUE;
        g_blendState = device->CreateBlendState(blendStateSetup);
    }

    void Done()
    {
        delete g_blendState;

        MaterialManager::Free(g_material);

        delete g_vertexBuffer;
        delete g_layout;
        delete g_vertexShader;
        delete g_pixelShader;
        delete g_vertexShaderCode;
        delete g_pixelShaderCode;

        g_device = NULL;
    }

    // note: to render 2D, we'd need to make the view/perspective matrix transform optional. this is doable with defines
    void Render3D(const char* text, DirectX::XMVECTOR pos, DirectX::XMFLOAT4 colour)
    {
        float x = DirectX::XMVectorGetX(pos);
        float y = DirectX::XMVectorGetY(pos);
        float z = DirectX::XMVectorGetZ(pos);

        g_device->SetPerObjectConstants(DirectX::XMMatrixIdentity(), NULL);
        g_device->SetVertexShader(g_vertexShader);
        g_device->SetPixelShader(g_pixelShader);
        g_device->SetVertexBuffer(g_vertexBuffer);
        g_device->SetMaterial(g_material);
        g_device->SetTopology(Device::Topology_TriStrip);

        g_device->PushBlendState(g_blendState); // TODO: text shouldn't ztest or (more importantly) zwrite either

        z = z ? z : g_textDepth;

        float fontPixels = 8.0f;
#if 0 // 2d
        float displayCharsX = Device::Width / fontPixels;
        float displayCharsY = Device::Height / fontPixels;
        float charW = 1.0f / displayCharsX;
        float charH = 1.0f / displayCharsY;
#else
        float charW = g_textScale;
        float charH = g_textScale;
#endif

        const char* textStart = text;
        for (;*text; ++text, x += charW)
        {
            // this is horribly inefficient, but very usable
            // not intended for production use in this state
            unsigned char c = *(unsigned char*)text;

            float umin = (c % 16) / 16.0f;
            float vmin = (c / 16) / 16.0f;
            float umax = umin + (1 / 16.0f);
            float vmax = vmin + (1 / 16.0f);

            Vertex* vertex = (Vertex*)g_device->Map(g_vertexBuffer);

#if 0
            vertex[0].position = DirectX::XMFLOAT3(x, y, z);
            vertex[1].position = DirectX::XMFLOAT3(x + charW, y, z);
            vertex[2].position = DirectX::XMFLOAT3(x, y + charH, z);
            vertex[3].position = DirectX::XMFLOAT3(x + charW, y + charH, z);

            for(unsigned int i = 0; i < 4; ++i)
                DirectX::XMStoreFloat3(&vertex[i].position, DirectX::XMVector3Transform(DirectX::XMLoadFloat3(&vertex[i].position), g_cameraRotate));
#else
            vertex[0].position = DirectX::XMFLOAT3(0, 0, 0);
            vertex[1].position = DirectX::XMFLOAT3(0 + charW, 0, 0);
            vertex[2].position = DirectX::XMFLOAT3(0, 0 + charH, 0);
            vertex[3].position = DirectX::XMFLOAT3(0 + charW, 0 + charH, 0);

            for (unsigned int i = 0; i < 4; ++i)
            {
                vertex[i].position.x += (text - textStart) * charW;
                DirectX::XMStoreFloat3(&vertex[i].position, DirectX::XMVector3Transform(DirectX::XMLoadFloat3(&vertex[i].position), g_cameraRotate));
                vertex[i].position.x += x;
                vertex[i].position.y += y;
                vertex[i].position.z += z;
            }

            x -= charW; // undoes what the end of the loop will do
#endif
            
            // vmax/min usage flipped due to upside down texture
            vertex[0].texcoord = DirectX::XMFLOAT2(umin, vmax);
            vertex[1].texcoord = DirectX::XMFLOAT2(umax, vmax);
            vertex[2].texcoord = DirectX::XMFLOAT2(umin, vmin);
            vertex[3].texcoord = DirectX::XMFLOAT2(umax, vmin);

            vertex[0].colour = vertex[1].colour = vertex[2].colour = vertex[3].colour = colour;

            g_device->Unmap(g_vertexBuffer);

            g_device->Draw(4, 0);
        }
 
        g_device->PopBlendState();
    }
}