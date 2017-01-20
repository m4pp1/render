#include "stdafx.h"
#include "Loader/AssImp/AssImpSceneLoader.h"
#include "Loader/AssImp/AssImpMaterialLoader.h"
#include "Loader/AssImp/AssImpMeshLoader.h"
#include "Loader/AssImp/AssImpLoaderHacks.h"
#include "SceneObject/LightObject.h"
#include "SceneObject/MeshSceneObject.h"
#include "DebugUtil/Log.h"

#include "contrib/assimp/include/cimport.h"
#include "contrib/assimp/include/scene.h"
#include "contrib/assimp/include/postprocess.h"

#ifdef _DEBUG
#pragma comment(lib, "src/contrib/assimp/lib/debug/assimpd.lib")
#pragma comment(lib, "src/contrib/assimp/lib/debug/zlibstaticd.lib")
#else
#pragma comment(lib, "src/contrib/assimp/lib/release/assimp.lib")
#pragma comment(lib, "src/contrib/assimp/lib/release/zlibstatic.lib")
#endif

//#define DEBUG_ADD_ALL_ASSIMP_VIEWER_FLAGS

DirectX::XMMATRIX GetNodeLocalMatrix(const aiNode* srcNode)
{
    const aiMatrix4x4& srcMatrix = srcNode->mTransformation;
    DirectX::XMMATRIX dstMatrix = DirectX::XMLoadFloat4x4((DirectX::XMFLOAT4X4*)&srcMatrix);
    assert(sizeof(srcMatrix) == sizeof(dstMatrix));

    dstMatrix = DirectX::XMMatrixTranspose(dstMatrix);

    return dstMatrix;
}

void RecursiveImport(const char* filename, const aiScene* srcScene, const aiNode* srcNode, SceneObject* dstParent)
{
    DirectX::XMMATRIX dstMatrix = GetNodeLocalMatrix(srcNode);
    dstParent->SetLocalMatrix(dstMatrix);

    // note: AssImp uses multiple meshes per node, because a mesh can only have one material
    // so objects are naturally broken up into different nodes.
    // this is going to complicate instancing, as you aren't just instancing a mesh, but a hierarchy of nodes.
    for (unsigned int i = 0; i < srcNode->mNumMeshes; ++i)
    {
        unsigned int srcMeshId = srcNode->mMeshes[i];
        aiMesh* srcMesh = srcScene->mMeshes[srcMeshId];
        unsigned int srcMeshMaterialId = srcMesh->mMaterialIndex;
        aiMaterial* srcMaterial = srcScene->mMaterials[srcMeshMaterialId];

        char materialName[256]; // aiGetMaterialString(data, AI_MATKEY_NAME, &name) returns error
        sprintf_s(materialName, "%s-material#%d", filename, srcMeshMaterialId);
        Material* dstMaterial = AssImpLoadMaterial(srcMaterial, materialName);

        Mesh* dstMesh = AssImpLoadMesh(srcMesh, srcMaterial, dstMaterial, srcScene, srcNode);
        MeshSceneObject* meshSceneObject = new MeshSceneObject(dstMesh);

        std::string meshName = srcMesh->mName.C_Str();
        if (!meshName.size())
        {
            char buf[256];
            sprintf_s(buf, "%s-obj%d", filename, srcMeshId);
            meshName = buf;
        }
        meshSceneObject->SetName(meshName); // TODO: possibly set the name on the mesh itself too?

        //NO,DONE_ON_PARENT:meshSceneObject->SetLocalMatrix(dstMatrix);

        dstParent->AddChild(meshSceneObject);

        //break; //HACK:only add first mesh
    }

    for (unsigned int i = 0; i < srcNode->mNumChildren; ++i)
    {
        const aiNode* srcChild = srcNode->mChildren[i];
        SceneObject* dstChild = new SceneObject();

        dstChild->SetName(srcChild->mName.C_Str());
        dstParent->AddChild(dstChild);

        RecursiveImport(filename, srcScene, srcChild, dstChild);
    }
}

void AddDirLightFromRotation(SceneObject* attachObject, const char* name, const DirectX::XMFLOAT3& dir, int r, int g, int b, float intensity)
{
    DirectX::XMMATRIX mtx = DirectX::XMMatrixRotationRollPitchYaw(
        dir.x / 360.0f * (2.0f * (float)M_PI),
        dir.y / 360.0f * (2.0f * (float)M_PI),
        dir.z / 360.0f * (2.0f * (float)M_PI));
    DirectX::XMVECTOR look = mtx.r[2];

    Light light;
    
    light.m_isPoint = false;
    DirectX::XMStoreFloat3(&light.m_vector, look);

    light.m_colour.x = ((float)r / 255.0f) * intensity;
    light.m_colour.y = ((float)g / 255.0f) * intensity;
    light.m_colour.z = ((float)b / 255.0f) * intensity;
    light.m_radius = 0;

    LightObject* lightObject = new LightObject(light);
    lightObject->SetName(name);
    attachObject->AddChild(lightObject);
}

aiNode* FindNodeForLight(aiNode* node, const aiString& name)
{
    if (node->mName == name)
        return node;

    aiNode** childBegin = node->mChildren;
    aiNode** childEnd = childBegin + node->mNumChildren;

    for (aiNode** childPtr = childBegin; childPtr < childEnd; ++childPtr)
    {
        aiNode* child = *childPtr;
        aiNode* result = FindNodeForLight(child, name);

        if (result)
            return result;
    }

    return NULL;
}

void AddLights(const aiScene* srcScene, SceneObject* attachObject)
{
    for (unsigned int i = 0; i < srcScene->mNumLights; ++i)
    {
        const aiLight* srcLight = srcScene->mLights[i];

        const aiNode* srcNode = FindNodeForLight(srcScene->mRootNode, srcLight->mName);
        assert(srcNode);

        DirectX::XMMATRIX matrix = GetNodeLocalMatrix(srcNode); // should really be world matrix

        Light dstLight;
        bool valid = false;

        dstLight.m_colour = DirectX::XMFLOAT3(
            srcLight->mColorDiffuse.r,
            srcLight->mColorDiffuse.g,
            srcLight->mColorDiffuse.b);

        switch (srcLight->mType)
        {
        case aiLightSource_DIRECTIONAL:
            if (srcLight->mDirection.x || srcLight->mDirection.y || srcLight->mDirection.z) // stupid loader
            {
                dstLight.m_isPoint = false;
                dstLight.m_vector = DirectX::XMFLOAT3(
                    srcLight->mDirection.x,
                    srcLight->mDirection.y,
                    srcLight->mDirection.z);
                valid = true;
            }
            break;

        case aiLightSource_POINT:
            {
                DirectX::XMVECTOR vec = DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(
                    srcLight->mPosition.x,
                    srcLight->mPosition.y,
                    srcLight->mPosition.z));
                vec = DirectX::XMVector3TransformCoord(vec, matrix);

                DirectX::XMStoreFloat3((DirectX::XMFLOAT3*)&dstLight.m_vector, vec);

                // TODO: if it has constant_attenuation, then it's really a directional light
                // with an infinite radius
                dstLight.m_radius = 1000.0f; 

                dstLight.m_isPoint = true;
                valid = true;
            }
            break;

        default:
            valid = false;
            break;
        }

        if (valid)
        {
            LightObject* lightObject = new LightObject(dstLight);
            lightObject->SetName(srcLight->mName.C_Str());

            attachObject->AddChild(lightObject);
        }
    }

    if (AssImpLoaderHack_Get() == LadyBirdMissingCubeMap)
    {
        AddDirLightFromRotation(attachObject, "shit-BackLight", DirectX::XMFLOAT3(-148.2f, -36.54f, 98.42f),     0x77, 0x99, 0xb6, 0.5f * 0.75f);
        AddDirLightFromRotation(attachObject, "shit-FillLight", DirectX::XMFLOAT3(-90.0f, 50.878f, -50.878f),    0xe5, 0xd4, 0xb4, 0.5f * 0.85f);
        AddDirLightFromRotation(attachObject, "shit-KeyLight",  DirectX::XMFLOAT3 (-51.577f, -31.859f, 15.703f), 0xff, 0xfb, 0xf4, 0.5f * 1.0f);
    }
}

void AssImpLoadScene(const char* filename, SceneObject* attachObject)
{
    AssImpLoaderHack_Set(filename);

    unsigned int loaderFlags = 
        aiProcess_CalcTangentSpace |
        aiProcess_Triangulate |
        aiProcess_JoinIdenticalVertices |
        aiProcess_SortByPType |
        aiProcess_GenSmoothNormals | //aiProcess_GenNormals | // use one or the other GenNormals is pretty poor tbh

#ifdef DEBUG_ADD_ALL_ASSIMP_VIEWER_FLAGS
        // from assimp_view.cpp ppstep
        aiProcess_CalcTangentSpace | // calculate tangents and bitangents if possible
        aiProcess_JoinIdenticalVertices | // join identical vertices/ optimize indexing
        aiProcess_ValidateDataStructure | // perform a full validation of the loader's output
        aiProcess_ImproveCacheLocality | // improve the cache locality of the output vertices
        aiProcess_RemoveRedundantMaterials | // remove redundant materials
        aiProcess_FindDegenerates | // remove degenerated polygons from the import
        aiProcess_FindInvalidData | // detect invalid model data, such as invalid normal vectors
        aiProcess_GenUVCoords | // convert spherical, cylindrical, box and planar mapping to proper UVs
        aiProcess_TransformUVCoords | // preprocess UV transformations (scaling, translation ...)
        aiProcess_FindInstances | // search for instanced meshes and remove them by references to one master
        aiProcess_LimitBoneWeights | // limit bone weights to 4 per vertex
        aiProcess_OptimizeMeshes | // join small meshes, if possible;
        aiProcess_SplitByBoneCount | // split meshes with too many bones. Necessary for our (limited) hardware skinning shader
                                        // from assimp_view.cpp LoadThreadProc()
        aiProcess_GenSmoothNormals | // generate smooth normal vectors if not existing
        aiProcess_SplitLargeMeshes | // split large, unrenderable meshes into submeshes
        aiProcess_Triangulate | // triangulate polygons with more than 3 edges
        aiProcess_ConvertToLeftHanded | // convert everything to D3D left handed space
        aiProcess_SortByPType // make 'clean' meshes which consist of a single typ of primitives
#endif
        aiProcess_ConvertToLeftHanded;

    const aiScene* scene = aiImportFile(filename, loaderFlags);

    if (!scene)
    {
        Log("%s\n", aiGetErrorString());
        assert(false);
    }
    else
    {
        RecursiveImport(filename, scene, scene->mRootNode, attachObject);

        AddLights(scene, attachObject);

        if (AssImpLoaderHack_Get() == KarenMeshWithInvalidUVChannel)
        {
            float scale = 3;
            DirectX::XMMATRIX matrix = attachObject->GetLocalMatrix();
            DirectX::XMMATRIX scaleMatrix = DirectX::XMMatrixScaling(scale, scale, scale);
            DirectX::XMMATRIX newMatrix = DirectX::XMMatrixMultiply(matrix, scaleMatrix);

            attachObject->SetLocalMatrix(newMatrix);
        }

        aiReleaseImport(scene);
    }
}