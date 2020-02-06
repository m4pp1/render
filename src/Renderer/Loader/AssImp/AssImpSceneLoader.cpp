#include "stdafx.h"
#include "Renderer/Loader/AssImp/AssImpSceneLoader.h"
#include "Renderer/Loader/AssImp/AssImpMaterialLoader.h"
#include "Renderer/Loader/AssImp/AssImpMeshLoader.h"
#include "Renderer/Loader/AssImp/AssImpLoaderHacks.h"
#include "Renderer/Loader/AssImp/AssImpLightLoader.h"
#include "Renderer/Loader/AssImp/AssImpHelper.h"
#include "Renderer/Material/GenericMaterial.h"
#include "Renderer/Scene/Object/MeshSceneObject.h"
#include "Renderer/Scene/Resources/Resources.h"
#include "System/Log.h"
#include "System/Timer.h"

#include "contrib/assimp/include/cimport.h"
#include "contrib/assimp/include/scene.h"
#include "contrib/assimp/include/postprocess.h"

#ifdef _DEBUG
    // enable this to use the debug version of the loader, i'm assuming this is going to catch additional problems
    // otherwise use the release version which is significantly faster, particularly for complicated scenes (eh, sponza?!)
    //#define ASSIMP_DEBUG_LOADER
#endif

#ifdef ASSIMP_DEBUG_LOADER
#pragma comment(lib, "src/contrib/assimp/lib/debug/assimpd.lib")
#pragma comment(lib, "src/contrib/assimp/lib/debug/zlibstaticd.lib")
#else
#pragma comment(lib, "src/contrib/assimp/lib/release/assimp.lib")
#pragma comment(lib, "src/contrib/assimp/lib/release/zlibstatic.lib")
#endif

//#define DEBUG_ADD_ALL_ASSIMP_VIEWER_FLAGS

SceneObject* CreateSceneObject(const aiScene* srcScene, const aiNode* srcNode, SceneObject* sceneObjectParent, const ResourceParams& params)
{
    const aiLight* srcLight = FindLightInScene(srcScene, srcNode->mName);
    SceneObject* dstSceneObject;
    bool createLight = (srcLight) && ((params.GetFlags() & ResourceParams::LoadFlags_NoLights) == 0);

#if !defined(DEFERRED_LIGHTING)
    // karen has too many lights for a non-deferred render
    if (AssImpLoaderHack_Get() == KarenMeshWithInvalidUVChannel)
        createLight = false;
#endif

    if (createLight)
        dstSceneObject = CreateLight(srcNode, srcLight);
    else
        dstSceneObject = new SceneObject();

    dstSceneObject->SetName(srcNode->mName.C_Str());

    if (sceneObjectParent)
        sceneObjectParent->AddChild(dstSceneObject);

    return dstSceneObject;
}

void RecursiveImport(const char* filename, const ResourceParams& params, const aiScene* srcScene, const aiNode* srcNode, UniqueMaterialManager& materialManager, SceneObject* dstParent)
{
    DirectX::XMMATRIX dstMatrix = AssImpGetNodeLocalMatrix(srcNode);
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

        if (AssImpLoaderHack_Get() == AlexWithGarbageDiffuse && !strcmp(materialName, "Alex.FBX-material#0"))
            continue; // first model is a nose without any normals, for some reason. model has a nose elsewhere

        // TODO: see pskloader.cpp, it's possible we can reuse materials
        GenericMaterialSetup materialSetup;
        AssImpLoadMaterial(srcMaterial, materialName, params, materialSetup);

        Mesh* dstMesh = AssImpLoadMesh(srcMesh, params, srcMaterial, materialSetup, srcScene, srcNode, materialManager);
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
        if (AssImpLoaderHack_Get() == WitcherAsset)
        {
            // witcher assets have a lot of repetition for reusable parts, then two full low-lod models at the end
            #if 1
            i = srcNode->mNumChildren - 1; 
            #else
            if (i == 6)
                break; // skip after first N assets
            #endif
        }

        const aiNode* srcChild = srcNode->mChildren[i];
        SceneObject* dstChild = CreateSceneObject(srcScene, srcChild, dstParent, params);

        RecursiveImport(filename, params, srcScene, srcChild, materialManager, dstChild);
    }
}

void AssImpLoadScene(const char* filename, const ResourceParams& params, SceneObject* attachObject)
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

    const aiScene* scene;
    {
        Timer timer;
        Log("aiImportFile(%s)...\n", filename);
        scene = aiImportFile(filename, loaderFlags);
        Log("done in %.02f seconds\n", timer.Update());
    }

    if (!scene)
    {
        Log("%s\n", aiGetErrorString());
        assert(false);
    }
    else
    {
        UniqueMaterialManager* materialManager = CreateUniqueMaterialManager();
        {
            Timer timer;
            Log("RecursiveImport()...\n");
            RecursiveImport(filename, params, scene, scene->mRootNode, *materialManager, attachObject);
            Log("done in %.02f seconds\n", timer.Update());
        }
        DestroyUniqueMaterialManager(materialManager);

        //AssImpLoadLights(scene, attachObject);

        if (AssImpLoaderHack_Get() == KarenMeshWithInvalidUVChannel)
        {
            float scale = 1;
            DirectX::XMMATRIX matrix = attachObject->GetLocalMatrix();
            DirectX::XMMATRIX scaleMatrix = DirectX::XMMatrixScaling(scale, scale, scale);
            DirectX::XMMATRIX newMatrix = DirectX::XMMatrixMultiply(matrix, scaleMatrix);

            attachObject->SetLocalMatrix(newMatrix);
        }
        else if (AssImpLoaderHack_Get() == Sponza)
        {
            float scale = 0.01f;
            DirectX::XMMATRIX matrix = attachObject->GetLocalMatrix();
            DirectX::XMMATRIX scaleMatrix = DirectX::XMMatrixScaling(scale, scale, scale);
            DirectX::XMMATRIX newMatrix = DirectX::XMMatrixMultiply(matrix, scaleMatrix);

            attachObject->SetLocalMatrix(newMatrix);
        }
        else if (AssImpLoaderHack_Get() == WitcherAsset)
        {
            DirectX::XMMATRIX matrix = attachObject->GetLocalMatrix();
            matrix *= DirectX::XMMatrixRotationX((float)M_PI / 2.0f); // so default rotation rotates around waist
            matrix *= DirectX::XMMatrixRotationY((float)M_PI); // so the model faces us by default
            attachObject->SetLocalMatrix(matrix);
        }

        aiReleaseImport(scene);
    }
}