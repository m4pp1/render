#include "stdafx.h"
#include "Mesh/Mesh.h"
#include "Shader.h"
#include "Device.h"
#include "VertexBuffer.h" // only need this to delete
#include "Material/MaterialManager.h"

#include "contrib/assimp/include/scene.h"
#include <D3D11.h>

#define UV0

struct Vertex
{
    DirectX::XMFLOAT3 position;
    #ifdef UV0
    DirectX::XMFLOAT2 uv;
    #endif
};

Mesh::Mesh(Device* device, const aiMesh* mesh, class Material* material)
    :   m_material(material)
{
    assert(mesh->mPrimitiveTypes == aiPrimitiveType_TRIANGLE);

    // TODO: reuse: we need a pool of these. nb. relative path is also a hack
    // probably we'd hash the Setup as that contains all the info
    // the return is then refcounted using something easy to automatically release
    ShaderCode::Setup vertexSetup(ShaderCode::Vertex, L"../SimpleVertex.hlsl");
    ShaderCode::Setup pixelSetup(ShaderCode::Pixel, L"../SimplePixel.hlsl");

    #ifdef UV0
    vertexSetup.AddDefine("DIFFUSE", "1");
    pixelSetup.AddDefine("DIFFUSE", "1");
    #endif

    m_vertexShaderCode = ShaderCode::Compile(vertexSetup);

    m_pixelShaderCode = ShaderCode::Compile(pixelSetup);

    m_vertexShader = device->CreateVertexShader(m_vertexShaderCode); // probably we should addRef code and store it in an shader abstraction
    m_pixelShader = device->CreatePixelShader(m_pixelShaderCode); // ditto

    D3D11_INPUT_ELEMENT_DESC layoutStruct[] =
    {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0,  D3D11_INPUT_PER_VERTEX_DATA, 0 },
        #ifdef UV0
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,    0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        #endif
    };

    m_layout = device->CreateLayout(
        &layoutStruct[0],
        ARRAYSIZE(layoutStruct),
        m_vertexShaderCode);

    // use an stl vector for ease of use debugging loader
    std::vector<Vertex> dstVertices; 
    dstVertices.resize(mesh->mNumVertices);

    Vertex* dstVertex = &dstVertices[0];
    Vertex* dstVertexEnd = dstVertex + mesh->mNumVertices;
    aiVector3D* srcVertex = mesh->mVertices;
    aiVector3D* srcUV = mesh->mTextureCoords[0];
    for (; dstVertex < dstVertexEnd; ++dstVertex, ++srcVertex, ++srcUV)
    {
        dstVertex->position.x = srcVertex->x;
        dstVertex->position.y = srcVertex->y;
        dstVertex->position.z = srcVertex->z;
        #ifdef UV0
        dstVertex->uv.x = srcUV->x;
        dstVertex->uv.y = 1.0f - srcUV->y;
        #endif
    }

    m_vertexBuffer = device->CreateVertexBuffer(&dstVertices[0], sizeof(Vertex), mesh->mNumVertices, m_layout);
    m_numVertices = mesh->mNumVertices;

    std::vector<UINT32> dstIndices;
    dstIndices.resize(mesh->mNumFaces * 3);
    UINT32* dstIndex = &dstIndices[0];
    for (aiFace* srcFace = mesh->mFaces; srcFace < mesh->mFaces + mesh->mNumFaces; ++srcFace)
    {
        assert(srcFace->mNumIndices == 3);
        for (unsigned int p = 0; p < 3; ++p)
        {
            *dstIndex++ = srcFace->mIndices[p];
        }
    }

    m_indexBuffer = device->CreateIndexBuffer(&dstIndices[0], (UINT)dstIndices.size());
    m_numIndices = (UINT)dstIndices.size();
}

Mesh::~Mesh()
{
    MaterialManager::Free(m_material);

    m_vertexShader->Release();
    m_pixelShader->Release();
    delete m_vertexShaderCode;
    delete m_pixelShaderCode;

    delete m_vertexBuffer;
    m_indexBuffer->Release();
    m_layout->Release();
}

void Mesh::Render(Device* device, const DirectX::XMFLOAT4X4& matrix)
{
    device->SetWorldMatrix(DirectX::XMLoadFloat4x4(&matrix));
    device->SetVertexShader(m_vertexShader);
    device->SetPixelShader(m_pixelShader);
    device->SetVertexBuffer(m_vertexBuffer);
    device->SetIndexBuffer(m_indexBuffer);
    device->SetMaterial(m_material);
    device->SetTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    device->DrawIndexed(m_numIndices, 0, 0);
}