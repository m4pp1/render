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

#include "Buffer/ConstantBuffer.h"

float Terrain::m_scale = 20.0f;
float Terrain::m_heightScale = 1.0f;
float Terrain::m_normalScale = 8.0f; // extreme!
int Terrain::m_subDiv = 2048;

Terrain::Terrain(Device* device, const char* textureFilename)
{
    m_heightMap = TextureManager::Load(textureFilename, false, true);
    m_colourMap = TextureManager::Load("HeightColours.tga", false, true);

    TextureSamplerSetup samplerSetup;
    samplerSetup.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
    samplerSetup.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;
    m_heightMapSampler = device->CreateTextureSampler(samplerSetup);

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
    size_t numVertices = m_subDiv * m_subDiv;
    Vertex* vertices = new Vertex[numVertices];
    Vertex* v = vertices;
    for (size_t z = 0; z < m_subDiv; ++z)
    {
        for (size_t x = 0; x < m_subDiv; ++x)
        {
            float uf = (float)x / (float)m_subDiv;
            float vf = (float)z / (float)m_subDiv;

            float xf = (uf * m_scale) - (m_scale / 2.0f);
            float zf = (vf * m_scale) - (m_scale / 2.0f);

            v->m_pos = DirectX::XMFLOAT3(xf, 0.0f, zf * -1.0f);

            v->m_uv = DirectX::XMFLOAT2(uf, vf);

            v++;
        }
    }

    m_vertexBuffer = device->CreateVertexBuffer(ResourceName("TerrainVB"), vertices, (UINT)layout->GetStructSize(), (UINT)numVertices, layout.get(), true);
    m_numVertices = numVertices;

    delete[] vertices;

    // index buffer
    size_t numIndices = (m_subDiv * 4) * (m_subDiv);
    UINT32* indices = new UINT32[numIndices];
    UINT32* iptr = indices;
    int i = 0;
    for (int z = 0; z < m_subDiv; ++z)
    {
        for (int x = 0; x < m_subDiv; ++x, ++i)
        {

            *iptr++ = i;
            *iptr++ = i + m_subDiv;
        }

        --i;
        i += m_subDiv;

        for (int x = 0; x < m_subDiv; ++x, --i)
        {

            *iptr++ = i;
            *iptr++ = i + m_subDiv;
        }
    }

    m_indexBuffer = device->CreateIndexBuffer(ResourceName("TerrainIB"), indices, (UINT)numIndices);
    m_numIndices = numIndices;

    delete[] indices;

    // constant buffer
    m_vertexConstantBuffer = device->CreateConstantBuffer(ResourceName("TerrainVCB"), NULL, sizeof(VertexCB), true);

    RebuildPixelConstantBuffer();

    //
    RegisterRangedFloat("Terrain.HeightScale", m_heightScale, 0.5f, 4.0f);
    RegisterRangedFloat("Terrain.NormalScale", m_normalScale, 0.1f, 2.0f);
}

Terrain::~Terrain()
{
    TextureManager::Free(m_heightMap);
    TextureManager::Free(m_colourMap);
    delete m_heightMapSampler;

    delete m_vertexBuffer;
    delete m_vertexShader;
    delete m_pixelShader;
    
    delete m_vertexConstantBuffer;
}

void Terrain::RebuildPixelConstantBuffer()
{
    Device* device = Device::Get();

    VertexCB* cb = (VertexCB*)device->Map(m_vertexConstantBuffer);
    cb->m_scale = m_heightScale;
    cb->m_normalScale = m_normalScale;
    cb->m_pixelSize = 1.0f / m_subDiv;
    device->Unmap(m_vertexConstantBuffer);
}

void Terrain::Render(Device* device)
{
    ScopedDebugEvent marker(device, "Terrain");

    device->SetVertexShaderResource(0, m_heightMap, m_heightMapSampler);
    device->SetPixelShaderResource (0, m_colourMap, m_heightMapSampler);

    device->SetVertexConstantBuffer(Device::VertexConstantBufferID_PostProcess, m_vertexConstantBuffer);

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
