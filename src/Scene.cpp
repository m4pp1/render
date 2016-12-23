#include "stdafx.h"
#include "Scene.h"
#include "Device.h"
#include "Buffer/VertexBuffer.h"
#include "Texture/TextureManager.h"
#include "DebugUtil/Text.h"
#include "DebugUtil/Log.h"
#include "Resources/Resources.h"

const bool SceneDebug_CreateMultipleInstances = 0;

Scene::Scene()
    :   m_root(new SceneObject)
{
    m_recentDT.reserve(SmoothFrames);

    m_root->SetName("root");
}

Scene::~Scene()
{
    delete m_root;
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
    float dt = 0;
    for (size_t i = 0; i < m_recentDT.size(); ++i)
        dt += m_recentDT[i];
    dt /= m_recentDT.size();
    char a[64];
    sprintf_s(a, "%.02f fps", 1.0f / dt);
    Text::Render2D(a, DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(-1.0f, -1.0f, 0)), DirectX::XMFLOAT4(1, 1, 1, 1));

    m_root->RenderRecursive(device);
}

SceneObject* Scene::Import(const char* filename)
{
    struct SceneDump
    {
        static void Recurse(SceneObject* sceneObject, const unsigned int indent)
        {
            for (unsigned int i = 0; i < indent; ++i)
                Log(" ");
            Log("%s\n", sceneObject->GetName().c_str());

            // recurse
            SceneObject::SceneObjectList children = sceneObject->GetChildren();
            for (SceneObject::SceneObjectList::iterator iter = children.begin(); iter != children.end(); ++iter)
            {
                Recurse(*iter, indent+1);
            }
        }
    };

    Resource* resource = Resources::Load(filename);
    SceneObject* ret = NULL;

    size_t numInstancesToLoad = SceneDebug_CreateMultipleInstances ? 2 : 1;
    for(size_t i = 0; i < numInstancesToLoad; i++)
    {
        SceneObject* instance = Resources::CreateInstance(resource);
        m_root->AddChild(instance);

        if (!ret)
            ret = instance; // obviously this will only return the first for SceneDebug_CreateMultipleInstances

        if (SceneDebug_CreateMultipleInstances)
        {
            DirectX::XMMATRIX matrix = DirectX::XMMatrixTranslation(float(i) * 10.0f, 0, 0); // TODO: not ideal. this stomps over the loaded root matrix
            instance->SetLocalMatrix(matrix);
        }

        SceneDump::Recurse(instance, 0);
    }

    return ret;
}

Bounds Scene::CalcBounds() const
{
    struct Foo
    {
        static void UnionBounding(SceneObject* sceneObject, const DirectX::XMMATRIX& parentMatrix, Bounds& sceneBounds)
        {
            // transform matrix for this object
            DirectX::XMMATRIX matrix = DirectX::XMMatrixMultiply(sceneObject->GetLocalMatrix(), parentMatrix);
            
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
