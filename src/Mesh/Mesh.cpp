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

Mesh::Mesh(const aiMesh* mesh, class Material* material)
    :   m_material(material)
{
    Device* device = Device::Get();

    bool hasUV = mesh->HasTextureCoords(0);
    bool hasNormals = mesh->HasNormals();

    assert(mesh->mPrimitiveTypes == aiPrimitiveType_TRIANGLE);

    // TODO: reuse: we need a pool of these. nb. relative path is also a hack
    // probably we'd hash the Setup as that contains all the info
    // the return is then refcounted using something easy to automatically release
    ShaderCodeSetup vertexSetup(ShaderType_Vertex, L"../SimpleVertex.hlsl");
    ShaderCodeSetup pixelSetup(ShaderType_Pixel, L"../SimplePixel.hlsl");

    if (hasUV)
    {
        vertexSetup.AddDefine("DIFFUSE_TEXTURE", "1");
        pixelSetup.AddDefine("DIFFUSE_TEXTURE", "1");
    }

    if (hasNormals)
    {
        vertexSetup.AddDefine("LIGHTING", "1");
        pixelSetup.AddDefine("LIGHTING", "1");
    }

    m_vertexShaderCode = device->Compile(vertexSetup);
    m_pixelShaderCode = device->Compile(pixelSetup);

    m_vertexShader = device->CreateVertexShader(m_vertexShaderCode); // probably we should addRef code and store it in an shader abstraction
    m_pixelShader = device->CreatePixelShader(m_pixelShaderCode); // ditto

    VertexLayoutSetup layoutSetup;
    layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);

    if (hasUV)
        layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);

    if (hasNormals)
        layoutSetup.Add(VertexLayoutSetup::Semantic_Normal, 0, VertexLayoutSetup::Format_Float3);

    m_layout = device->CreateLayout(layoutSetup, m_vertexShaderCode);

    size_t structSize = m_layout->GetStructSize();
    size_t numFloats = (structSize / sizeof(float)) * mesh->mNumVertices;
    float* dstStart = new float[numFloats];

    aiVector3D* srcVertex = mesh->mVertices;
    aiVector3D* srcUV = mesh->mTextureCoords[0];
    aiVector3D* srcNormal = mesh->mNormals;
    for (float* dst = dstStart; dst < dstStart + numFloats; ++srcVertex, ++srcUV, ++srcNormal)
    {
        *dst++ = srcVertex->x;
        *dst++ = srcVertex->y;
        *dst++ = srcVertex->z;

        if (hasUV)
        {
            *dst++ = srcUV->x;
            *dst++ = 1.0f - srcUV->y;
        }

        if (hasNormals)
        {
            *dst++ = srcNormal->x;
            *dst++ = srcNormal->y;
            *dst++ = srcNormal->z;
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

    if (mesh->mNumVertices)
    {
        Bounds bounds;
        for (aiVector3D* srcVertex = mesh->mVertices; srcVertex < mesh->mVertices + mesh->mNumVertices; ++srcVertex)
        {
            DirectX::XMVECTOR pos = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*) srcVertex);

            bounds.Union(pos);
        }

        m_bounds = bounds;
    }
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

void Mesh::Render(Device* device)
{
    device->SetVertexShader(m_vertexShader);
    device->SetPixelShader(m_pixelShader);
    device->SetVertexBuffer(m_vertexBuffer);
    device->SetIndexBuffer(m_indexBuffer);
    device->SetMaterial(m_material);
    device->SetTopology(Device::Topology_TriList);
    device->DrawIndexed(m_numIndices, 0, 0);
}