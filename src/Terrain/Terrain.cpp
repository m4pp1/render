#include "stdafx.h"
#include "Terrain/Terrain.h"

#include "Texture/TextureSampler.h"
#include "Texture/TextureManager.h"
#include "Device.h"

#include "Shader/ShaderCode.h"
#include "Shader/ShaderCodeSetup.h"
#include "Shader/VertexShader.h"
#include "Shader/PixelShader.h"
#include "Buffer/VertexLayout.h"
#include "Buffer/VertexLayoutSetup.h"
#include "Buffer/VertexBuffer.h"
#include "Buffer/IndexBuffer.h"

#include "Buffer/ConstantBuffer.h"
#include "FileSystem.h"

float Terrain::m_scale = 20.0f;
float Terrain::m_heightScale = 1.0f;
float Terrain::m_normalScale = 8.0f; // extreme!
float Terrain::m_textureTiling[Terrain::num_BlendTexture] =
{
    1.0f, // sand
    3.0f, // grass
    1.0f, 
    1.0f
};
int Terrain::m_subDiv = 1024;
float Terrain::m_forceRockAngle = 0.44f;

const char* Terrain::m_blendTextureFilename[Terrain::num_BlendTexture]
{
    "Ground10_1.dds",//"Stones_01_UV_H_CM_1.jpg",//"13-beach-brown-sand-seamless.jpg",
    "ef238b5a703395ae88807b1e5eb4c5ad.dds",//"3-lawn-seamless-grass-texture.jpg",
    "Rock_02_UV_H_CM_1.dds",
    "Ice Cube.jpg",
};

Terrain::Terrain(Device* device, const char* textureFilename)
{
    // textures
    m_heightMap = TextureManager::Load(textureFilename, false, true);
    m_colourMap = TextureManager::Load("HeightColours.tga", false, true);

    FileSystem::PushCWD("terrain");
    for (size_t i = 0; i < num_BlendTexture; ++i)
    {
        m_blendTexture[i] = TextureManager::Load(m_blendTextureFilename[i], false, false);
    }
    FileSystem::PopCWD();

    // samplers
    TextureSamplerSetup samplerSetup;
    m_blendSampler = device->CreateTextureSampler(samplerSetup);

    samplerSetup.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
    samplerSetup.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;
    m_heightMapSampler = device->CreateTextureSampler(samplerSetup);

    // shaders
    ShaderCodeSetup vertexSetup(ShaderType_Vertex, "TerrainVertex.hlsl", true);
    ShaderCodeSetup pixelSetup(ShaderType_Pixel, "TerrainPixel.hlsl", true);

    pixelSetup.AddDefine("LIGHTING", "1");

    std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertexSetup));
    std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(pixelSetup));

    VertexLayoutSetup layoutSetup;
    layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
    layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);

    std::unique_ptr<VertexLayout> layout = std::unique_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertexShaderCode.get()));
    assert(layout->GetStructSize() == sizeof(Vertex));

    m_vertexShader = device->CreateVertexShader(vertexShaderCode.get());
    m_pixelShader = device->CreatePixelShader(pixelShaderCode.get());

    // vertex buffer
    size_t numVertices = (m_subDiv + 1) * (m_subDiv + 1);
    Vertex* vertices = new Vertex[numVertices];
    Vertex* v = vertices;
    for (size_t z = 0; z <= m_subDiv; ++z)
    {
        for (size_t x = 0; x <= m_subDiv; ++x)
        {
            float uf = (float)x / (float)m_subDiv;
            float vf = (float)z / (float)m_subDiv;

            float xf = uf - 0.5f;
            float zf = vf - 0.5f;

            v->m_pos = DirectX::XMFLOAT3(xf, 0.0f, zf);

            v->m_uv = DirectX::XMFLOAT2(uf, vf);

            v++;
        }
    }

    m_vertexBuffer = device->CreateVertexBuffer(ResourceName("TerrainVB"), vertices, (UINT)layout->GetStructSize(), (UINT)numVertices, layout.get(), true);
    m_numVertices = numVertices;

    delete[] vertices;

    // index buffer
    size_t numIndices = ((m_subDiv + 1) * 2 + 2) * (m_subDiv + 1);
    UINT32* indices = new UINT32[numIndices];
    UINT32* iptr = indices;
    int i = 0;
    for (int z = 0; z <= m_subDiv - 1; ++z)
    {
        for (int x = 0; x <= m_subDiv; ++x, ++i)
        {
            *iptr++ = i;
            *iptr++ = i + (m_subDiv + 1);
        }

        // degenerates
        *iptr++ = (i - 1) + (m_subDiv + 1); // last vertex of first row
        *iptr++ = i; // first vertex of second row
    }

    m_indexBuffer = device->CreateIndexBuffer(ResourceName("WaterIB"), indices, (UINT)numIndices);
    m_numIndices = numIndices;

    delete[] indices;

    // constant buffer
    m_vertexConstantBuffer = device->CreateConstantBuffer(ResourceName("TerrainVCB"), NULL, sizeof(VertexCB), true);
    m_pixelConstantBuffer = device->CreateConstantBuffer(ResourceName("TerrainPCB"), NULL, sizeof(PixelCB), true);

    RebuildPixelConstantBuffer();

    // tweakables
    RegisterRangedFloat("Terrain.HeightScale", m_heightScale, 0.5f, 4.0f);
    RegisterRangedFloat("Terrain.NormalScale", m_normalScale, 0.1f, 2.0f);
    RegisterRangedFloat("Terrain.TileSand",  m_textureTiling[0], 1.0f, 64.0f);
    RegisterRangedFloat("Terrain.TileGrass", m_textureTiling[1], 1.0f, 64.0f);
    RegisterRangedFloat("Terrain.TileRock",  m_textureTiling[2], 1.0f, 64.0f);
    RegisterRangedFloat("Terrain.TileSnow", m_textureTiling[3], 1.0f, 64.0f);
    RegisterRangedFloat("Terrain.ForceRockAngle", m_forceRockAngle, 0.0f, 1.0f);
}

Terrain::~Terrain()
{
    for (size_t i = 0; i < num_BlendTexture; ++i)
        TextureManager::Free(m_blendTexture[i]);

    TextureManager::Free(m_heightMap);
    TextureManager::Free(m_colourMap);
    delete m_heightMapSampler;

    delete m_vertexBuffer;
    delete m_indexBuffer;

    delete m_vertexShader;
    delete m_pixelShader;
    
    delete m_vertexConstantBuffer;
    delete m_pixelConstantBuffer;
}

void Terrain::RebuildPixelConstantBuffer()
{
    Device* device = Device::Get();

    VertexCB* vcb = (VertexCB*)device->Map(m_vertexConstantBuffer);
    vcb->m_scale = m_heightScale;
    vcb->m_normalScale = m_normalScale;
    vcb->m_pixelSize = 1.0f / m_subDiv;
    for (UINT i = 0; i < num_BlendTexture; ++i)
        vcb->m_textureTiling[i] = m_textureTiling[i];
    device->Unmap(m_vertexConstantBuffer);

    PixelCB* pcb = (PixelCB*)device->Map(m_pixelConstantBuffer);
    pcb->m_forceRockAngle = m_forceRockAngle;
    device->Unmap(m_pixelConstantBuffer);
}

void Terrain::Render(Device* device)
{
    ScopedDebugEvent marker(device, "Terrain");

    DirectX::XMMATRIX scaleMatrix = DirectX::XMMatrixScaling(m_scale, m_heightScale, m_scale);
    device->SetPerObjectConstants(scaleMatrix);

    device->SetVertexShaderResource(0, m_heightMap, m_heightMapSampler);
#if 0
    device->SetPixelShaderResource (0, m_colourMap, m_heightMapSampler);
#else
    for (UINT i = 0; i < num_BlendTexture; ++i)
        device->SetPixelShaderResource(i, m_blendTexture[i], m_blendSampler);
#endif

    device->SetVertexConstantBuffer(Device::VertexConstantBufferID_PostProcess, m_vertexConstantBuffer);
    device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PostProcess, m_pixelConstantBuffer);

    device->SetVertexShader(m_vertexShader);
    device->SetPixelShader(m_pixelShader);

    device->SetVertexBuffer(m_vertexBuffer);

#if 0
    device->SetTopology(Device::Topology_Points);
    device->Draw((UINT)m_numVertices, 0);
#else
    device->SetIndexBuffer(m_indexBuffer);

    device->SetTopology(Device::Topology_TriStrip);
    device->DrawIndexed((UINT)m_numIndices, 0, 0);
#endif
}
