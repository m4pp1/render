#include "stdafx.h"
#include "Renderer/Loader/AssImp/AssImpMeshLoader.h"
#include "Renderer/Loader/AssImp/AssImpSkinnedSkeletonLoader.h"
#include "Renderer/Loader/AssImp/AssImpAnimationLoader.h"
#include "Renderer/Loader/AssImp/AssImpLoaderHacks.h"
#include "Renderer/Material/GenericMaterial.h"
#include "Renderer/Mesh/Mesh.h"
#include "Renderer/Mesh/Animation/Skeleton.h"
#include "Renderer/Mesh/Animation/Instance/MeshAnimator.h"
#include "Renderer/Resources/ResourceParams.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Base/Buffer/VertexLayout.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/Material/MaterialSlot.h"
#include "RenderAPI/Base/State/DepthStencilState.h"
#include "RenderAPI/Base/State/BlendState.h"

#include "contrib/assimp/include/mesh.h"
#include "contrib/assimp/include/material.h"

const bool MeshLoaderDebug_LoadWeights = 1; // disabling will also disable animation
const bool MeshLoaderDebug_AllowSpecular = 1;

void AddMaterialSlotDefinesIfPresent(const char* name, Material* material, GenericMaterialSlotID slotId, const struct aiMesh* mesh, ShaderCodeSetup& vertexSetup, ShaderCodeSetup& pixelSetup)
{
    unsigned int uvChannel;
    if (material->GetUVChannelForMaterialSlotID(ShaderType_Frag, slotId, uvChannel)) // TODO: doesn't handle vertex slots in any way :S
    {
        if (AssImpLoaderHack_Get() == KarenMeshWithInvalidUVChannel)
            uvChannel = 0;

        //if (AssImpLoaderHack_Get() == AlexWithGarbageDiffuse && !mesh->GetNumUVChannels())
        //    return;

        assert(uvChannel < mesh->GetNumUVChannels());

        vertexSetup.AddTextureDefines(name, uvChannel);
        pixelSetup.AddTextureDefines(name, uvChannel);
    }
}

Mesh* AssImpLoadMesh(const struct aiMesh* mesh, const ResourceParams& params, const struct aiMaterial* srcMaterial, Material* material, const struct aiScene* srcScene, const struct aiNode* meshNode)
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

    aiColor3D diffuseColour;
    if (srcMaterial->Get(AI_MATKEY_COLOR_DIFFUSE, diffuseColour) == aiReturn_SUCCESS)
        hasMeshColour = true;

    assert(mesh->mPrimitiveTypes == aiPrimitiveType_TRIANGLE);

    // TODO: reuse: we need a pool of these. nb. relative path is also a hack
    // probably we'd hash the Setup as that contains all the info
    // the return is then refcounted using something easy to automatically release
    ShaderCodeSetup vertexSetup(ShaderType_Vert, "SimpleVertex.hlsl", true);
    ShaderCodeSetup pixelSetup(ShaderType_Frag, "SimplePixel.hlsl", true);

    AddMaterialSlotDefinesIfPresent("DIFFUSE_TEXTURE", material, MaterialSlotID_Diffuse0, mesh, vertexSetup, pixelSetup);

    pixelSetup.AddDefine("AMBIENT_LIGHTING", "1");

    if (hasNormals)
    {
        vertexSetup.AddDefine("LIGHTING", "1");
        pixelSetup.AddDefine ("LIGHTING", "1");

        vertexSetup.AddDefine("DIFFUSE_LIGHTING", "1");
        pixelSetup.AddDefine ("DIFFUSE_LIGHTING", "1");

        aiColor3D specularColour;
        if (srcMaterial->Get(AI_MATKEY_COLOR_SPECULAR, specularColour) == aiReturn_SUCCESS && MeshLoaderDebug_AllowSpecular)
        {
            vertexSetup.AddDefine("SPECULAR_LIGHTING", "1");
            pixelSetup.AddDefine ("SPECULAR_LIGHTING", "1");
        }

        AddMaterialSlotDefinesIfPresent("NORMAL_TEXTURE",    material, MaterialSlotID_Normal0, mesh, vertexSetup, pixelSetup);
        AddMaterialSlotDefinesIfPresent("HEIGHTMAP_TEXTURE", material, MaterialSlotID_Height0, mesh, vertexSetup, pixelSetup);
        AddMaterialSlotDefinesIfPresent("SPECULAR_TEXTURE",  material, MaterialSlotID_Specular0, mesh, vertexSetup, pixelSetup);
        AddMaterialSlotDefinesIfPresent("REFLECT_TEXTURE",   material, MaterialSlotID_Reflect0, mesh, vertexSetup, pixelSetup); // TODO: this doesn't use a UV channel, so we shouldn't mark it as used

		/*MAT_TODO:
        const MaterialSlotData* normalSlotData = material->GetMaterialSlotData(MaterialSlotID_Normal0);
        if (normalSlotData && normalSlotData->m_isX2Bias)
            pixelSetup.AddDefine("NORMAL_TEXTURE_ALREADY_X2BIASED", "1");*/
        
#ifdef VULKAN
        // hacked out assert until tangents working
#else
        if (material->HasMaterialSlot(ShaderType_Frag, MaterialSlotID_Normal0) ||
            material->HasMaterialSlot(ShaderType_Frag, MaterialSlotID_Height0) ||
            material->HasMaterialSlot(ShaderType_Frag, MaterialSlotID_Specular0))
        {
            assert(hasTangents); // pixel shader will fail without these
        }
#endif

        if (hasTangents)
        {
            vertexSetup.AddDefine("HAS_TANGENTS_AND_BINORMALS", "1");
            pixelSetup.AddDefine("HAS_TANGENTS_AND_BINORMALS", "1");
        }
    }

    if (hasVertexColours)
    {
        vertexSetup.AddDefine("VERTEX_COLOURS", "1");
        pixelSetup.AddDefine("VERTEX_COLOURS", "1");
    }

    if (hasMeshColour)
    {
        vertexSetup.AddDefine("DIFFUSE_COLOUR", "1");
        pixelSetup.AddDefine("DIFFUSE_COLOUR", "1");
    }

    if (hasBones)
        vertexSetup.AddDefine("SKINNING", "1");

    // apply params, now everything else is done
    params.ApplyToShaderCodeSetup(vertexSetup, pixelSetup);

    Device* device = Device::Get();

    std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertexSetup));
    std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(pixelSetup));

    VertexShader* vertexShader = device->CreateVertexShader(vertexShaderCode.get());
    PixelShader* pixelShader = device->CreatePixelShader(pixelShaderCode.get());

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

    std::unique_ptr<VertexLayout> layout = std::unique_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertexShaderCode.get()));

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

    std::string pipelineName = material->GetName();
    pipelineName.append("Pipeline"); // does this already have "Material" on the end?

    RasteriserStateSetup rasteriserStateSetup;
    DepthStencilStateSetup depthStencilStateSetup;
    BlendStateSetup blendStateSetup;

    int isTwoSided;
    CullMode cullMode;
    if (srcMaterial->Get(AI_MATKEY_TWOSIDED, isTwoSided) == aiReturn_SUCCESS)
        cullMode = (isTwoSided != 0) ? CullMode_None : CullMode_Back;
    else
        cullMode = CullMode_None;
    rasteriserStateSetup.m_cullMode = cullMode;

    // TODO: this is quite strange
    // this should be being handled in something like ResourceParams::ApplyToMaterialSetup() eg. ApplyToPipelineSetup()
    if (params.GetFlags() & ResourceParams::LoadFlags_ForceTransparent)
        blendStateSetup.AlphaBlend = true;

    // no idea why cube has no backface culling
    if (params.GetFlags() & ResourceParams::LoadFlags_ForceBackfaceCulling)
        rasteriserStateSetup.m_cullMode = CullMode_Back;

    PipelineState* pipelineState = device->CreatePipelineState(
        pipelineName,
        vertexShaderCode.get(),
        pixelShaderCode.get(),
        NULL, // MAT_TODO: ?
        layout.get(),
        Device::Topology::Topology_TriList,
        rasteriserStateSetup,
        depthStencilStateSetup,
        blendStateSetup);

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
