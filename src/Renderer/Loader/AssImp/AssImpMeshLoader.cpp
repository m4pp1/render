#include "stdafx.h"
#include "Renderer/Loader/AssImp/AssImpMeshLoader.h"
#include "Renderer/Loader/AssImp/AssImpSkinnedSkeletonLoader.h"
#include "Renderer/Loader/AssImp/AssImpAnimationLoader.h"
#include "Renderer/Loader/AssImp/AssImpLoaderHacks.h"
#include "Renderer/Material/GenericMaterial.h"
#include "Renderer/Mesh/Mesh.h"
#include "Renderer/Mesh/Animation/Skeleton.h"
#include "Renderer/Mesh/Animation/Instance/MeshAnimator.h"
#include "Renderer/Scene/Resources/ResourceParams.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Base/Buffer/VertexLayout.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "System/crc32.h"

#include "contrib/assimp/include/mesh.h"
#include "contrib/assimp/include/material.h"

#define USE_MATERIAL_MANAGER

const bool MeshLoaderDebug_LoadWeights = 1; // disabling will also disable animation
const bool MeshLoaderDebug_AllowSpecular = 1;

//
// UniqueMaterialManager
//

int gUnique_GetCalls = 0;
int gUnique_BuildCalls = 0;

class UniqueMaterialManager
{
public:
    struct UniqueMaterialData
    {
        VertexLayoutSetup               m_layoutSetup;
        std::shared_ptr<VertexLayout>   m_layout;
        std::shared_ptr<ShaderCode>     m_code[num_ShaderType];
    };

    const UniqueMaterialData* Get(Device* device, const struct aiMesh* srcMesh, const GenericMaterialSetup& materialSetup, const ShaderDefineVector* additionalDefines, const VertexLayoutSetup& layoutSetup)
    {
        uint32_t key = BuildUniqueMaterialKey(srcMesh, materialSetup, additionalDefines);
        TUniqueMaterialKeyMap::const_iterator iter = m_map.find(key);

        gUnique_GetCalls++;

        if (iter == m_map.end())
        {
            gUnique_BuildCalls++;

            UniqueMaterialData data;
            PopulateData(data, device, srcMesh, materialSetup, additionalDefines, layoutSetup);

            m_map[key] = data;
            return &m_map[key];
        }

        return &iter->second;
    }

private:
    uint32_t BuildUniqueMaterialKey(const struct aiMesh* mesh, const GenericMaterialSetup& materialSetup, const ShaderDefineVector* additionalDefines)
    {
        RollingCRC crc;
        uint32_t flags = 0;

        if (mesh->HasTextureCoords(0))          flags |= 0x01;
        if (mesh->HasTextureCoords(1))          flags |= 0x02;
        if (mesh->HasNormals())                 flags |= 0x04;
        if (mesh->HasTangentsAndBitangents())   flags |= 0x08;
        if (mesh->HasVertexColors(0))           flags |= 0x10;
        if (mesh->mNumBones != 0)               flags |= 0x20;
        crc.Add(flags);

        for (int i = 0; i < num_ShaderType; ++i)
        {
            const ShaderDefineVector& defines = materialSetup.GetDefines((ShaderType)i);

            CRCDefineVector(crc, defines);
            CRCDefineVector(crc, additionalDefines[i]);
        }

        return crc.Get();
    }

    void CRCDefineVector(RollingCRC& crc, const ShaderDefineVector& defines)
    {
        for (const ShaderDefine& define : defines)
        {
            crc.Add(define.name);
            crc.Add(define.value);
        }
    }

    void PopulateData(UniqueMaterialData& data, Device* device, const struct aiMesh* mesh, const GenericMaterialSetup& materialSetup, const ShaderDefineVector* additionalDefines, const VertexLayoutSetup& layoutSetup)
    {
        ShaderCodeSetup vertSetup(ShaderType_Vert, "GenericVertex.hlsl", &materialSetup.GetDefines(ShaderType_Vert), true);
        ShaderCodeSetup fragSetup(ShaderType_Frag, "GenericPixel.hlsl",  &materialSetup.GetDefines(ShaderType_Frag), true);

        for (int i = 0; i < num_ShaderType; ++i)
        {
            for (const ShaderDefine& define : additionalDefines[i])
            {
                if (i == ShaderType_Vert)
                    vertSetup.AddDefine(define.name.c_str(), define.value.c_str());
                else if (i == ShaderType_Frag)
                    fragSetup.AddDefine(define.name.c_str(), define.value.c_str());
            }
        }

        data.m_code[ShaderType_Vert] = std::shared_ptr<ShaderCode>(device->Compile(vertSetup));
        data.m_code[ShaderType_Frag] = std::shared_ptr<ShaderCode>(device->Compile(fragSetup));

        data.m_layoutSetup = layoutSetup;
        data.m_layout = std::shared_ptr<VertexLayout>(device->CreateLayout(layoutSetup, data.m_code[ShaderType_Vert].get()));
    }

private:
    typedef std::map<uint32_t, UniqueMaterialData> TUniqueMaterialKeyMap;
    TUniqueMaterialKeyMap m_map;
};

UniqueMaterialManager* CreateUniqueMaterialManager()
{
    return new UniqueMaterialManager;
}

void DestroyUniqueMaterialManager(UniqueMaterialManager* manager)
{
    delete manager;
}

//
// AssImpLoadMesh()
//

Mesh* AssImpLoadMesh(const struct aiMesh* mesh, const ResourceParams& params, const struct aiMaterial* srcMaterial, const GenericMaterialSetup& materialSetup, const struct aiScene* srcScene, const struct aiNode* meshNode, UniqueMaterialManager& materialManager)
{
    if (AssImpLoaderHack_Get() == ClaraCubeWithDuplicatedVertices)
        const_cast<aiMesh*>(mesh)->mNumVertices = 24; // hack for cube.fbx

    Skeleton* skeleton = NULL;
    AnimationSet* animSet = NULL;
    MeshWeightData meshWeightData;

    if (mesh->mNumBones != 0)
    {
        meshWeightData.resize(mesh->mNumVertices);
        skeleton = AssImpLoadSkinnedSkeleton(mesh, srcScene, meshNode, meshWeightData);

        animSet = AssImpLoadAnimationSet(skeleton, srcScene);
    }

    bool hasUV0 = mesh->HasTextureCoords(0);
    bool hasUV1 = mesh->HasTextureCoords(1);
    bool hasNormals = mesh->HasNormals();
    bool hasTangents = mesh->HasTangentsAndBitangents();
    bool hasVertexColours = mesh->HasVertexColors(0);
    bool hasMeshColour = false;
    bool hasBones = (MeshLoaderDebug_LoadWeights) && (mesh->mNumBones != 0);

    // remove unused uv channels to avoid vulkan complaining about unused attributes
    if (hasUV0 && !materialSetup.IsUVChannelRequired(ShaderType_Frag, 0))
        hasUV0 = false;

    if (hasUV1 && !materialSetup.IsUVChannelRequired(ShaderType_Frag, 1))
        hasUV1 = false;

    aiColor3D diffuseColour;
    if (srcMaterial->Get(AI_MATKEY_COLOR_DIFFUSE, diffuseColour) == aiReturn_SUCCESS)
        hasMeshColour = true;

    assert(mesh->mPrimitiveTypes == aiPrimitiveType_TRIANGLE);

    // TODO: reuse: we need a pool of these. nb. relative path is also a hack
    // probably we'd hash the Setup as that contains all the info
    // the return is then refcounted using something easy to automatically release
#ifdef USE_MATERIAL_MANAGER
    ShaderDefineVector stageDefines[num_ShaderType];

    // some wrapper code to avoid changing the below immediately
    struct Help
    {
        Help(ShaderDefineVector& vector) 
            : m_vector(vector) 
        {
        }

        void AddDefine(const char* name, const char* value)
        {
            m_vector.push_back(ShaderDefine(name, value));
        }

        ShaderDefineVector& m_vector;
    };
    Help vertSetup(stageDefines[ShaderType_Vert]);
    Help fragSetup(stageDefines[ShaderType_Frag]);
#else
    ShaderCodeSetup vertSetup(ShaderType_Vert, "GenericVertex.hlsl", &materialSetup.GetDefines(ShaderType_Vert), true);
    ShaderCodeSetup fragSetup(ShaderType_Frag, "GenericPixel.hlsl",  &materialSetup.GetDefines(ShaderType_Frag), true);
#endif

    //AddMaterialSlotDefinesIfPresent("DIFFUSE_TEXTURE", material, GenericMaterialSlotID_Diffuse0, mesh, vertSetup, fragSetup);

    fragSetup.AddDefine("AMBIENT_LIGHTING", "1");

    if (hasNormals)
    {
        vertSetup.AddDefine("LIGHTING", "1");
        fragSetup.AddDefine ("LIGHTING", "1");

        vertSetup.AddDefine("DIFFUSE_LIGHTING", "1");
        fragSetup.AddDefine ("DIFFUSE_LIGHTING", "1");

        aiColor3D specularColour;
        if (srcMaterial->Get(AI_MATKEY_COLOR_SPECULAR, specularColour) == aiReturn_SUCCESS && MeshLoaderDebug_AllowSpecular)
        {
            vertSetup.AddDefine("SPECULAR_LIGHTING", "1");
            fragSetup.AddDefine ("SPECULAR_LIGHTING", "1");
        }

#ifdef VULKAN
        // hacked out assert until tangents working << TODO:?!
#else
        if (materialSetup.HasMaterialSlot(ShaderType_Frag, GenericMaterialSlotID_Normal0) ||
            materialSetup.HasMaterialSlot(ShaderType_Frag, GenericMaterialSlotID_Height0) ||
            materialSetup.HasMaterialSlot(ShaderType_Frag, GenericMaterialSlotID_Specular0))
        {
            assert(hasTangents); // pixel shader will fail without these
        }
#endif

        if (hasTangents)
        {
            vertSetup.AddDefine("HAS_TANGENTS_AND_BINORMALS", "1");
            fragSetup.AddDefine("HAS_TANGENTS_AND_BINORMALS", "1");
        }
    }

    if (hasVertexColours)
    {
        vertSetup.AddDefine("VERTEX_COLOURS", "1");
        fragSetup.AddDefine("VERTEX_COLOURS", "1");
    }

    if (hasMeshColour)
    {
        vertSetup.AddDefine("DIFFUSE_COLOUR", "1");
        fragSetup.AddDefine("DIFFUSE_COLOUR", "1");
    }

    if (hasBones)
        vertSetup.AddDefine("SKINNING", "1");

    // apply params, now everything else is done
#ifdef USE_MATERIAL_MANAGER
    params.ApplyToDefinesVector(vertSetup.m_vector, fragSetup.m_vector);
#else
    params.ApplyToShaderCodeSetup(vertSetup, fragSetup);
#endif

    Device* device = Device::Get();

#ifdef USE_MATERIAL_MANAGER
#else
    std::shared_ptr<ShaderCode> vertexShaderCode = std::shared_ptr<ShaderCode>(device->Compile(vertSetup));
    std::shared_ptr<ShaderCode> pixelShaderCode = std::shared_ptr<ShaderCode>(device->Compile(fragSetup));
#endif

    VertexLayoutSetup layoutSetup;
    layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);

    if (hasUV0)
        layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);

    if (hasUV1)
        layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 1, VertexLayoutSetup::Format_Float2);

	if (hasNormals)
		layoutSetup.Add(VertexLayoutSetup::Semantic_Normal,   0, VertexLayoutSetup::Format_Float3);

	if (hasTangents)
	{
		layoutSetup.Add(VertexLayoutSetup::Semantic_BiNormal, 0, VertexLayoutSetup::Format_Float3);
		layoutSetup.Add(VertexLayoutSetup::Semantic_Tangent,  0, VertexLayoutSetup::Format_Float3);
	}

	if (hasVertexColours)
        layoutSetup.Add(VertexLayoutSetup::Semantic_Colour, 0, VertexLayoutSetup::Format_Float4);

    if (hasBones)
    {
        layoutSetup.Add(VertexLayoutSetup::Semantic_BlendIndices, 0, VertexLayoutSetup::Format_Float4);
        layoutSetup.Add(VertexLayoutSetup::Semantic_BlendWeight, 0, VertexLayoutSetup::Format_Float4);
    }

#ifdef USE_MATERIAL_MANAGER
    const UniqueMaterialManager::UniqueMaterialData* uniqueData = materialManager.Get(device, mesh, materialSetup, stageDefines, layoutSetup);
    std::shared_ptr<VertexLayout> layout = std::shared_ptr<VertexLayout>(uniqueData->m_layout);
#else
    std::shared_ptr<VertexLayout> layout = std::shared_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertexShaderCode.get()));
#endif

    size_t structSize = layout->GetStructSize();
    size_t numFloats = (structSize / sizeof(float)) * mesh->mNumVertices;
    float* dstStart = new float[numFloats];

    aiVector3D* srcVertex = mesh->mVertices;
    aiVector3D* srcUV0 = mesh->mTextureCoords[0];
    aiVector3D* srcUV1 = mesh->mTextureCoords[1];
    aiVector3D* srcNormal = mesh->mNormals;
    aiVector3D* srcBiNormal = mesh->mBitangents;
    aiVector3D* srcTangent = mesh->mTangents;
    aiColor4D* srcColour = mesh->mColors[0];
    MeshWeightData::const_iterator vertexWeightIter = meshWeightData.begin();
    for (float* dst = dstStart; dst < dstStart + numFloats;)
    {
        *dst++ = srcVertex->x;
        *dst++ = srcVertex->y;
        *dst++ = srcVertex->z;
        ++srcVertex;

        if (hasUV0)
        {
            *dst++ = srcUV0->x;
            *dst++ = srcUV0->y;
            ++srcUV0;
        }

        if (hasUV1)
        {
            *dst++ = srcUV1->x;
            *dst++ = srcUV1->y;
            ++srcUV1;
        }

        if (hasNormals)
        {
            *dst++ = srcNormal->x;
            *dst++ = srcNormal->y;
            *dst++ = srcNormal->z;
            ++srcNormal;
        }

        if (hasTangents)
        {
            *dst++ = srcBiNormal->x;
            *dst++ = srcBiNormal->y;
            *dst++ = srcBiNormal->z;
            ++srcBiNormal;

            *dst++ = srcTangent->x;
            *dst++ = srcTangent->y;
            *dst++ = srcTangent->z;
            ++srcTangent;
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
            for (size_t pad = weightData.size(); pad < Device::MaxInfluencesPerBone; ++pad)
                *dst++ = 0.0f;

            // output blend weights (with padding)
            for (PerVertexWeightData::const_iterator weightIter = weightData.begin(); weightIter != weightData.end(); ++weightIter)
                *dst++ = weightIter->boneWeight;
            for (size_t pad = weightData.size(); pad < Device::MaxInfluencesPerBone; ++pad)
                *dst++ = 0;

            ++vertexWeightIter;
        }
    }

    VertexBuffer* vertexBuffer = device->CreateVertexBuffer(ResourceName("assImpVB"), dstStart, (UINT)structSize, mesh->mNumVertices, layout.get(), false);
    unsigned int numVertices = mesh->mNumVertices;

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

    IndexBuffer* indexBuffer = device->CreateIndexBuffer(ResourceName("assImpIB"), &dstIndices[0], (UINT)dstIndices.size());
    UINT numIndices = (UINT)dstIndices.size();

    Bounds bounds;
    if (mesh->mNumVertices)
    {
        for (aiVector3D* srcVertex = mesh->mVertices; srcVertex < mesh->mVertices + mesh->mNumVertices; ++srcVertex)
        {
            DirectX::XMVECTOR pos = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*) srcVertex);

            bounds.Union(pos);
        }
    }

    std::string pipelineName = materialSetup.m_name;
    pipelineName.append("Pipeline"); // does this already have "Material" on the end?

    PipelineStateSetup pipelineStateSetup(
#ifdef USE_MATERIAL_MANAGER
        uniqueData->m_code[ShaderType_Vert],
        uniqueData->m_code[ShaderType_Frag],
#else
        vertexShaderCode,
        pixelShaderCode,
#endif
        layout,
        DeviceTopology_TriList);

    int isTwoSided;
    CullMode cullMode;
    if (srcMaterial->Get(AI_MATKEY_TWOSIDED, isTwoSided) == aiReturn_SUCCESS)
        cullMode = (isTwoSided != 0) ? CullMode_None : CullMode_Back;
    else
        cullMode = CullMode_None;
    pipelineStateSetup.m_rasterisation.m_cullMode = cullMode;

    // no idea why cube has no backface culling
    if (params.GetFlags() & ResourceParams::LoadFlags_ForceBackfaceCulling)
        pipelineStateSetup.m_rasterisation.m_cullMode = CullMode_Back;

    // TODO: this is quite strange
    // this should be being handled in something like ResourceParams::ApplyToMaterialSetup() eg. ApplyToPipelineSetup()
    if (params.GetFlags() & ResourceParams::LoadFlags_ForceTransparent)
        pipelineStateSetup.m_defaultBlend.m_blendMode = BlendMode_Alpha;

    PipelineState* pipelineState = device->CreatePipelineState(pipelineName, pipelineStateSetup);

    Material* material = MaterialManager::GetAndAddRef(materialSetup.m_name);
    if (!material)
        material = MaterialManager::Alloc(pipelineState, materialSetup);

#ifdef MESH_DEBUG
    MeshDebugData debugData;
    debugData.m_layout = layoutSetup;
    debugData.m_numVertices = numVertices;
    debugData.m_streamData = (unsigned char*)dstStart;
#endif

    Mesh* newMesh = new Mesh(
        pipelineState,
        vertexBuffer,
        indexBuffer,
        numIndices,
        animSet,
        material,
        bounds,
#ifdef MESH_DEBUG
        &debugData);
#else
        NULL);
#endif 

    delete[] dstStart;

    return newMesh;
}
