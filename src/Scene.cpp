#include "stdafx.h"
#include "Scene.h"
#include "Device.h"
#include "Buffer/VertexBuffer.h"
#include "Material/MaterialManager.h"
#include "Material/MaterialSetup.h"
#include "Texture/TextureManager.h"
#include "DebugUtil/Text.h"

#include "Loader/AssImp/AssImpMeshLoader.h"

#include "SceneObject/MeshSceneObject.h" // not good
#include "Mesh/Mesh.h" // not good

#include "contrib/assimp/include/cimport.h"
#include "contrib/assimp/include/scene.h"
#include "contrib/assimp/include/postprocess.h"
#pragma comment(lib, "src/contrib/assimp/lib/debug/assimpd.lib")
#pragma comment(lib, "src/contrib/assimp/lib/debug/zlibstaticd.lib")

//#define DEBUG_ADD_ALL_ASSIMP_VIEWER_FLAGS

struct Vertex
{
    DirectX::XMFLOAT3 position;
};

// "cube tristrip.txt"
Vertex g_cube[] =
{
#if 0
    // 1-------3-------4-------2 Cube = 8 vertices 
    // |  E __/|\__ A  |  H __/| ================= 
    // | __/   |   \__ | __/   | Single Strip: 4 3 7 8 5 3 1 4 2 7 6 5 2 1 
    // |/ D    | B    \|/    I | 12 triangles: A B C D E F G H I J K L 
    // 5-------8-------7-------6 
    //         |  C __/| 
    //         | __/   | 
    //         |/   J  | 
    //         5-------6 
    //         |\__ K  | 
    //         |   \__ | 
    //         |  L   \| Left D+E 
    //         1-------2 Right H+I 
    //         |\__ G  | Back K+L 
    //         |   \__ | Front A+B 
    //         |    F \| Top F+G 
    //         3-------4 Bottom C+J 
    { DirectX::XMFLOAT3(0.5, 0.5, 0.5) }, // 4 
    { DirectX::XMFLOAT3(-0.5, 0.5, 0.5) }, // 3 
    { DirectX::XMFLOAT3(0.5,-0.5, 0.5) }, // 7 A front 
    { DirectX::XMFLOAT3(-0.5,-0.5, 0.5) }, // 8 B front 
    { DirectX::XMFLOAT3(-0.5,-0.5,-0.5) }, // 5 C bottom 
    { DirectX::XMFLOAT3(-0.5, 0.5, 0.5) }, // 3 D right (actually left)
    { DirectX::XMFLOAT3(-0.5, 0.5,-0.5) }, // 1 E right (")
    { DirectX::XMFLOAT3(0.5, 0.5, 0.5) }, // 4 F top 
    { DirectX::XMFLOAT3(0.5, 0.5,-0.5) }, // 2 G top 
    { DirectX::XMFLOAT3(0.5,-0.5, 0.5) }, // 7 H left  (actually right)
    { DirectX::XMFLOAT3(0.5,-0.5,-0.5) }, // 6 I left 
    { DirectX::XMFLOAT3(-0.5,-0.5,-0.5) }, // 5 J bottom 
    { DirectX::XMFLOAT3(0.5, 0.5,-0.5) }, // 2 K back 
    { DirectX::XMFLOAT3(-0.5, 0.5,-0.5) }, // 1 L back
#else
    { DirectX::XMFLOAT3(  0.0f,  0.5f, 0.0f) },
    { DirectX::XMFLOAT3( 0.45f, -0.5f, 0.0f) },
    { DirectX::XMFLOAT3(-0.45f, -0.5f, 0.0f) }
#endif
};

Scene::Scene()
    :   m_root(new SceneObject)
{
    m_recentDT.reserve(SmoothFrames);

#if 0
    m_vertexShaderCode = ShaderCode::Compile(ShaderCode::Vertex, L"SimpleVertex.hlsl");
    m_pixelShaderCode = ShaderCode::Compile(ShaderCode::Pixel, L"SimplePixel.hlsl");

    m_vertexShader = device->CreateVertexShader(m_vertexShaderCode); // probably we should addRef code and store it in an shader abstraction
    m_pixelShader = device->CreatePixelShader(m_pixelShaderCode); // ditto

    //

    // {semantic:name,index},format,InputSlot,Offs,InputSlotClass,InstanceDataStepRate
    D3D11_INPUT_ELEMENT_DESC layoutStruct[] =
    {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0,  D3D11_INPUT_PER_VERTEX_DATA, 0 },
        //{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,    0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        //{ "NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };

    m_layout = device->CreateLayout(
        &layoutStruct[0],
        ARRAYSIZE(layoutStruct),
        m_vertexShaderCode);

    m_vertexBuffer = device->CreateVertexBuffer(g_cube, sizeof(g_cube[0]), ARRAYSIZE(g_cube), m_layout);
#else
    m_root->SetName("root");
#endif
}

Scene::~Scene()
{
#if 0
    m_vertexShader->Release();
    m_pixelShader->Release();
    delete m_vertexShaderCode;
    delete m_pixelShaderCode;

    delete m_vertexBuffer;
    m_layout->Release();
#else
    delete m_root;
#endif
}

void Scene::Update(float dt)
{
    if (m_recentDT.size() == SmoothFrames)
        m_recentDT.erase(m_recentDT.begin());
    m_recentDT.push_back(dt);

    m_root->UpdateRecursive(dt);
}

void Scene::Render(Device* device)
{
    device->Clear();
    device->SetPerFrameConstants();

    float dt = 0;
    for (size_t i = 0; i < m_recentDT.size(); ++i)
        dt += m_recentDT[i];
    dt /= m_recentDT.size();
    char a[64];
    sprintf_s(a, "%.02f fps", 1.0f / dt);
    Text::Render2D(a, DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(-1.0f, -1.0f, 0)), DirectX::XMFLOAT4(1, 1, 1, 1));

    m_root->RenderRecursive(device);
#if 0
    m_device->SetVertexShader(m_vertexShader);
    m_device->SetPixelShader(m_pixelShader);
    m_device->Set(m_vertexBuffer);
    m_device->Set(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_device->Draw(ARRAYSIZE(g_cube), 0);
#else
#endif
}

void Scene::Import(const char* filename)
{
    if (SetCurrentDirectory(L"models"))
    {
        const aiScene* scene = aiImportFile(filename, 
            aiProcess_CalcTangentSpace | 
            aiProcess_Triangulate | 
            aiProcess_JoinIdenticalVertices | 
            aiProcess_SortByPType |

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

            aiProcess_ConvertToLeftHanded);
        if (!scene)
        {
            OutputDebugStringA(aiGetErrorString());
            OutputDebugStringA("\n");
            assert(false);
        }
        else
        {
            Import(filename, scene);
            aiReleaseImport(scene);
        }

        SetCurrentDirectory(L"..");
    }
}

void Scene::Import(const char* filename, const aiScene* scene)
{
    Import(filename, scene, scene->mRootNode, m_root);
}

Material* CreateMaterial(aiMaterial* data)
{
    aiString name;
    aiReturn result = aiGetMaterialString(data, AI_MATKEY_NAME, &name);
    //assert(result == aiReturn_SUCCESS); << TODO: we don't always have a name. we need something unique :(

    MaterialSetup materialSetup;
    materialSetup.m_name = std::string(name.C_Str());

    for (unsigned int t = 0; t < data->GetTextureCount(aiTextureType_DIFFUSE); ++t)
    {
        aiString path;
        aiTextureMapping mapping = aiTextureMapping_UV;
        unsigned int texCoordIndex = 0;
        float blend = 1.0f;
        union { aiTextureOp op; UINT64 fudge; } textureOp; // these enums aren't properly padded to 64bit. without this, we corrupt the stack
        union { aiTextureMapMode mode; UINT64 fudge; } mapMode;
        textureOp.op = aiTextureOp_Multiply;
        mapMode.mode = aiTextureMapMode_Wrap;

        result = data->GetTexture(aiTextureType_DIFFUSE, t, &path, &mapping, &texCoordIndex, &blend, /*&op, &mode*/&textureOp.op, &mapMode.mode);
        assert(result == aiReturn_SUCCESS);
        assert(mapping == aiTextureMapping_UV);
        //TEMP_REMOVE:assert(texCoordIndex == 0);

        TextureSetup textureSetup;
        textureSetup.m_path = path.C_Str();

        TextureSamplerSetup::Addressing addressing = TextureSamplerSetup::num_Addressing;
        switch (mapMode.mode)
        {
        case aiTextureMapMode_Wrap:     addressing = TextureSamplerSetup::Addressing_Wrap;      break;
        case aiTextureMapMode_Clamp:    addressing = TextureSamplerSetup::Addressing_Clamp;     break;
        case aiTextureMapMode_Mirror:   addressing = TextureSamplerSetup::Addressing_Mirror;    break;
        default:                        assert(0);                                              break;
        }

        textureSetup.m_sampler.m_uAddressing = addressing;
        textureSetup.m_sampler.m_vAddressing = addressing;

        materialSetup.m_texture.push_back(textureSetup);
    }

    aiColor3D diffuseColour;
    if (data->Get(AI_MATKEY_COLOR_DIFFUSE, diffuseColour) == aiReturn_SUCCESS)
    {
        materialSetup.m_hasDiffuseColour = true;
        materialSetup.m_diffuseColour.x = diffuseColour.r;
        materialSetup.m_diffuseColour.y = diffuseColour.g;
        materialSetup.m_diffuseColour.z = diffuseColour.b;
        materialSetup.m_diffuseColour.w = 1.0f;
    }

    return MaterialManager::Load(materialSetup);
}

void Scene::Import(const char* filename, const aiScene* srcScene, const aiNode* srcNode, SceneObject* dstParent)
{
    const aiMatrix4x4& srcMatrix = srcNode->mTransformation;
    DirectX::XMMATRIX dstMatrix = DirectX::XMLoadFloat4x4((DirectX::XMFLOAT4X4*)&srcMatrix);
    assert(sizeof(srcMatrix) == sizeof(dstMatrix));

    dstMatrix = DirectX::XMMatrixTranspose(dstMatrix);
    dstParent->SetLocalMatrix(dstMatrix);

    // note: AssImp uses multiple meshes per node, because a mesh can only have one material
    // so objects are naturally broken up into different nodes.
    // this is going to complicate instancing, as you aren't just instancing a mesh, but a hierarchy of nodes.
    for(unsigned int i = 0; i < srcNode->mNumMeshes; ++i)
    {
        unsigned int srcMeshId = srcNode->mMeshes[i];
        aiMesh* srcMesh = srcScene->mMeshes[srcMeshId];
        unsigned int srcMeshMaterialId = srcMesh->mMaterialIndex;
        aiMaterial* srcMaterial = srcScene->mMaterials[srcMeshMaterialId];
        Material* dstMaterial = CreateMaterial(srcMaterial);

        Mesh* dstMesh = AssImpLoadMesh(srcMesh, dstMaterial, srcScene, srcNode);
        MeshSceneObject* meshSceneObject = new MeshSceneObject(dstMesh);
        meshSceneObject->SetName(srcMesh->mName.C_Str()); // TODO: possibly set the name on the mesh itself too?
        //NO,DONE_ON_PARENT:meshSceneObject->SetLocalMatrix(dstMatrix);

        dstParent->AddChild(meshSceneObject);
        meshSceneObject->SetParent(dstParent); // TODO: implicit?

        //break; //HACK:only add first mesh
    }

    for(unsigned int i = 0; i < srcNode->mNumChildren; ++i)
    {
        const aiNode* srcChild = srcNode->mChildren[i];
        SceneObject* dstChild = new SceneObject();
        
        dstChild->SetName(srcChild->mName.C_Str());
        dstParent->AddChild(dstChild);
        dstChild->SetParent(dstParent); // TODO: implicit?

        Import(filename, srcScene, srcChild, dstChild);
    }
}

Bounds Scene::CalcBounds() const
{
    struct Foo
    {
        static void UnionBounding(SceneObject* sceneObject, DirectX::XMMATRIX matrix, Bounds& sceneBounds)
        {
            // transform matrix for this object
            matrix = DirectX::XMMatrixMultiply(sceneObject->GetLocalMatrix(), matrix);
            
            // transform bounds for this object
            Bounds objectWorldBounds = sceneObject->GetLocalBounds().Transform(matrix);

            // update scene bounds
            sceneBounds.Union(objectWorldBounds);

            // recurse
            SceneObject::SceneObjectList children = sceneObject->GetChildren();
            for (SceneObject::SceneObjectList::iterator iter = children.begin(); iter != children.end(); ++iter)
            {
                UnionBounding(*iter, matrix, sceneBounds);
            }
        }
    };

    Bounds bounds;
    Foo::UnionBounding(m_root, DirectX::XMMatrixIdentity(), bounds);
    return bounds;
}
