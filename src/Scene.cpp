#include "stdafx.h"
#include "Scene.h"
#include "Device.h"
#include "Buffer/VertexBuffer.h"
#include "Texture/TextureManager.h"
#include "DebugUtil/Text.h"
#include "Loader/AssImp/AssImpSceneLoader.h"

#include "SceneObject/MeshSceneObject.h" // not good
#include "Mesh/Mesh.h" // not good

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
    AssImpLoadScene(filename, m_root);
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
