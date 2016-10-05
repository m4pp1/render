#include "stdafx.h"
#include "Mesh/Mesh.h"
#include "Shader/ShaderCode.h"
#include "Shader/VertexShader.h"
#include "Shader/PixelShader.h"
#include "Device.h"
#include "Buffer/VertexLayout.h"
#include "Buffer/VertexLayoutSetup.h"
#include "Buffer/VertexBuffer.h"
#include "Buffer/IndexBuffer.h"
#include "Material/MaterialManager.h"

#include "contrib/assimp/include/scene.h"

Mesh::Mesh(Device* device, const aiMesh* mesh, class Material* material)
    :   m_material(material)
{
    bool hasUV = (mesh->mNumUVComponents[0] == 2);

    assert(mesh->mPrimitiveTypes == aiPrimitiveType_TRIANGLE);

    // TODO: reuse: we need a pool of these. nb. relative path is also a hack
    // probably we'd hash the Setup as that contains all the info
    // the return is then refcounted using something easy to automatically release
    ShaderCode::Setup vertexSetup(ShaderCode::Vertex, L"../SimpleVertex.hlsl");
    ShaderCode::Setup pixelSetup(ShaderCode::Pixel, L"../SimplePixel.hlsl");

    if (hasUV)
    {
        vertexSetup.AddDefine("DIFFUSE", "1");
        pixelSetup.AddDefine("DIFFUSE", "1");
    }

    m_vertexShaderCode = ShaderCode::Compile(vertexSetup);
    m_pixelShaderCode = ShaderCode::Compile(pixelSetup);

    m_vertexShader = device->CreateVertexShader(m_vertexShaderCode); // probably we should addRef code and store it in an shader abstraction
    m_pixelShader = device->CreatePixelShader(m_pixelShaderCode); // ditto

    VertexLayoutSetup layoutSetup;
    layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
    if (hasUV)
        layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);

    m_layout = device->CreateLayout(layoutSetup, m_vertexShaderCode);

    size_t structSize = m_layout->GetStructSize();
    size_t numFloats = (structSize / sizeof(float)) * mesh->mNumVertices;
    float* dstStart = new float[numFloats];

    aiVector3D* srcVertex = mesh->mVertices;
    aiVector3D* srcUV = mesh->mTextureCoords[0];
    for (float* dst = dstStart; dst < dstStart + numFloats; ++srcVertex, ++srcUV)
    {
        *dst++ = srcVertex->x;
        *dst++ = srcVertex->y;
        *dst++ = srcVertex->z;

        if (hasUV)
        {
            *dst++ = srcUV->x;
            *dst++ = 1.0f - srcUV->y;
        }
    }

    m_vertexBuffer = device->CreateVertexBuffer(dstStart, (UINT)structSize, mesh->mNumVertices, m_layout);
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

    delete m_vertexShader;
    delete m_pixelShader;
    delete m_vertexShaderCode;
    delete m_pixelShaderCode;

    delete m_vertexBuffer;
    delete m_indexBuffer;
    delete m_layout;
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