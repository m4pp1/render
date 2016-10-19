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
#include "Material/Material.h"
#include "Material/MaterialManager.h"
#include "Mesh/Animation/Skeleton.h"
#include "Mesh/Animation/MeshAnimator.h"

#include "contrib/assimp/include/scene.h"

Mesh::Mesh(const aiMesh* mesh, class Material* material, const struct aiScene* srcScene, const struct aiNode* meshNode)
    :   m_material(material)
    ,   m_skeleton(NULL)
    ,   m_meshAnim(NULL)
{
    Device* device = Device::Get();

    MeshWeightData meshWeightData;

    if (mesh->mNumBones != 0)
    {
        meshWeightData.resize(mesh->mNumVertices);
        m_skeleton = BuildSkeleton(mesh, srcScene, meshNode, meshWeightData);

        m_meshAnim = MeshAnimator::CreateMeshAnimator(m_skeleton, srcScene);
    }

    bool hasUV = mesh->HasTextureCoords(0);
    bool hasNormals = mesh->HasNormals();
    bool hasVertexColours = mesh->HasVertexColors(0);
    bool hasMeshColour = material->m_hasDiffuseColour;
    bool hasBones = /*false;*/ (mesh->mNumBones != 0);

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

    if (hasVertexColours)
    {
        vertexSetup.AddDefine("VERTEX_COLOURS", "1");
        pixelSetup.AddDefine("VERTEX_COLOURS", "1");
    }

    if (hasMeshColour)
    {
        vertexSetup.AddDefine("OBJECT_COLOUR", "1");
        pixelSetup.AddDefine("OBJECT_COLOUR", "1");
    }

    if (hasBones)
        vertexSetup.AddDefine("SKINNING", "1");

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

    if (hasVertexColours)
        layoutSetup.Add(VertexLayoutSetup::Semantic_Colour, 0, VertexLayoutSetup::Format_Float4);

    if (hasBones)
    {
        layoutSetup.Add(VertexLayoutSetup::Semantic_BlendIndices, 0, VertexLayoutSetup::Format_Float4);
        layoutSetup.Add(VertexLayoutSetup::Semantic_BlendWeight, 0, VertexLayoutSetup::Format_Float4);
    }

    m_layout = device->CreateLayout(layoutSetup, m_vertexShaderCode);

    size_t structSize = m_layout->GetStructSize();
    size_t numFloats = (structSize / sizeof(float)) * mesh->mNumVertices;
    float* dstStart = new float[numFloats];

    aiVector3D* srcVertex = mesh->mVertices;
    aiVector3D* srcUV = mesh->mTextureCoords[0];
    aiVector3D* srcNormal = mesh->mNormals;
    aiColor4D* srcColour = mesh->mColors[0];
    MeshWeightData::const_iterator vertexWeightIter = meshWeightData.begin();
    for (float* dst = dstStart; dst < dstStart + numFloats;)
    {
        *dst++ = srcVertex->x;
        *dst++ = srcVertex->y;
        *dst++ = srcVertex->z;
        ++srcVertex;

        if (hasUV)
        {
            *dst++ = srcUV->x;
            *dst++ = srcUV->y;
            ++srcUV;
        }

        if (hasNormals)
        {
            *dst++ = srcNormal->x;
            *dst++ = srcNormal->y;
            *dst++ = srcNormal->z;
            ++srcNormal;
        }

        if (hasVertexColours)
        {
            *dst++ = srcColour->r;
            *dst++ = srcColour->g;
            *dst++ = srcColour->b;
            *dst++ = srcColour->a;
            ++srcColour;
        }

        if (hasBones)
        {
            const PerVertexWeightData& weightData = *vertexWeightIter;

            assert(weightData.size()); // every vertex should have *some* weighting

            // output blend indices (with padding)
            for (PerVertexWeightData::const_iterator weightIter = weightData.begin(); weightIter != weightData.end(); ++weightIter)
                *dst++ = (float)weightIter->boneIndex;
            for (size_t pad = weightData.size(); pad < MaxWeightsPerVertex; ++pad)
                *dst++ = 0.0f;

            // output blend weights (with padding)
            for (PerVertexWeightData::const_iterator weightIter = weightData.begin(); weightIter != weightData.end(); ++weightIter)
                *dst++ = weightIter->boneWeight;
            for (size_t pad = weightData.size(); pad < MaxWeightsPerVertex; ++pad)
                *dst++ = 0;

            ++vertexWeightIter;
        }
    }

    m_vertexBuffer = device->CreateVertexBuffer(dstStart, (UINT)structSize, mesh->mNumVertices, m_layout, false);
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

void Mesh::Update(float dt)
{
#if 1
    if (m_meshAnim && 1)
        m_meshAnim->Update(dt);
#endif
}

void Mesh::Render(Device* device, const DirectX::XMMATRIX& matrix)
{
    if (m_skeleton)
    {
        const std::vector<DirectX::XMMATRIX>& boneMatrices = m_meshAnim->GetBoneMatrices();

        if (boneMatrices.size())
            device->SetSkinningMatrices(&boneMatrices[0], boneMatrices.size());
        else
            device->SetSkinningMatrices(NULL, boneMatrices.size());
    }

    device->SetPerObjectConstants(matrix, m_material->m_hasDiffuseColour ? &m_material->m_diffuseColour : NULL);
    device->SetVertexShader(m_vertexShader);
    device->SetPixelShader(m_pixelShader);
    device->SetVertexBuffer(m_vertexBuffer);
    device->SetIndexBuffer(m_indexBuffer);
    device->SetMaterial(m_material);
    device->SetTopology(Device::Topology_TriList);
    device->DrawIndexed(m_numIndices, 0, 0);

    if (m_skeleton && 1)
        m_skeleton->Render(matrix);
}