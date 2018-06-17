#include "stdafx.h"
#include "Scene.h"
#include "Device.h"
#include "Buffer/VertexBuffer.h"
#include "Texture/TextureManager.h"
#include "DebugUtil/Text.h"
#include "DebugUtil/Log.h"
#include "Resources/Resources.h"
#include "Scene/SceneRenderPass.h"
#include "Scene/SceneVisTest.h"
#include "Scene/SceneGather.h"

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

    m_gatheredLights.clear();

    m_root->UpdateRecursive(this, dt);
}

void Scene::Render(Device* device)
{
    // this should probably not be here
    float dt = 0;
    for (size_t i = 0; i < m_recentDT.size(); ++i)
        dt += m_recentDT[i];
    dt /= m_recentDT.size();
    char a[64];
    sprintf_s(a, "%.02f fps", 1.0f / dt);
    Text::Render2D(a, DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(-1.0f, -1.0f, 0)), DirectX::XMFLOAT4(1, 1, 1, 1));

    // set lights to be used by all passes
    if (m_gatheredLights.size())
        SetSceneLights(device);

    // build culling object (ultimately could be octree etc)
    Camera* camera = device->GetCamera();
    Frustum frustum(*camera);
    SceneGatherData gatherData;
    Gather(camera, &frustum, gatherData);

    // main pass render
    RenderPass(device, gatherData.m_pass[SceneRenderPass_Opaque], SceneRenderPass_Opaque); // Scene can't be const?

    // light to target
    device->ApplyDeferredLighting();

    // transparent render
    RenderPass(device, gatherData.m_pass[SceneRenderPass_Transparent], SceneRenderPass_Transparent);
}

void Scene::Gather(Camera* camera, Frustum* frustum, SceneGatherData& gatherData) const
{
    SceneVisTest visTest(*frustum);
    m_root->GatherRecursive(camera, visTest, DirectX::XMMatrixIdentity(), gatherData);
}

void Scene::RenderPass(Device* device, const ScenePassGatherData& gatherData, const int sceneRenderPass) const
{
    ScopedDebugEvent scope(device, GetSceneRenderPassName((SceneRenderPass)sceneRenderPass));

    device->BeginScenePass(sceneRenderPass);

    for (ObjectGatherDataVector::const_iterator iter = gatherData.m_objects.begin(); iter != gatherData.m_objects.end(); ++iter)
    {
        const SceneObjectGatherData& data = *iter;
        data.m_sceneObject->RenderObject(device, data, sceneRenderPass);
    }

    device->EndScenePass();
}

void Scene::AddObject(SceneObject* object)
{
    m_root->AddChild(object);
}

void Scene::RemoveObject(SceneObject* object)
{
    m_root->RemoveChild(object);
}

SceneObject* Scene::Import(const char* filename, const ResourceParams& params)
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

    Resource* resource = Resources::Load(filename, params);
    SceneObject* parent = params.GetAttachObject() ? params.GetAttachObject() : m_root;
    SceneObject* ret = NULL;

    size_t numInstancesToLoad = SceneDebug_CreateMultipleInstances ? 2 : 1;
    for(size_t i = 0; i < numInstancesToLoad; i++)
    {
        SceneObject* instance = Resources::CreateInstance(resource);
        parent->AddChild(instance);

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

void Scene::SetSceneLights(Device* device)
{
    const LightingConfig& lightingConfig = device->GetLightingConfig();
    unsigned int numDirLightsRemaining = lightingConfig.GetNumDirLights();
    unsigned int numPointLightsRemaining = lightingConfig.GetNumPointLights();
    std::vector<Light> globalLights;
    std::vector<Light> deferredLights;

    // fill globalLights with whatever we have
    for (std::vector<Light*>::const_iterator iter = m_gatheredLights.begin(); iter != m_gatheredLights.end();)
    {
        Light* light = (*iter);
        bool removeIt = false;

        if (!light->m_isPoint && numDirLightsRemaining)
        {
            globalLights.push_back(*light);
            --numDirLightsRemaining;
            removeIt = true;
        }
        else if (light->m_isPoint && numPointLightsRemaining)
        {
            globalLights.push_back(*light);
            --numPointLightsRemaining;
            removeIt = true;
        }
        else
        {
            deferredLights.push_back(*light);
        }

        if (removeIt)
            iter = m_gatheredLights.erase(iter);
        else
            ++iter;
    }

    // fill remaining dir lights with black
    for (; numDirLightsRemaining; --numDirLightsRemaining)
    {
        Light dummy;
        dummy.m_colour = DirectX::XMFLOAT3(0, 0, 0);
        dummy.m_radius = 0;
        dummy.m_isPoint = false;
        globalLights.push_back(dummy);
    }

    // fill remaining point lights with black
    for (; numPointLightsRemaining; --numPointLightsRemaining)
    {
        Light dummy;
        dummy.m_colour = DirectX::XMFLOAT3(0, 0, 0);
        dummy.m_isPoint = true;
        globalLights.push_back(dummy);
    }

    // set global lights
    device->SetGlobalLights(DirectX::XMFLOAT3(0, 0, 0), &globalLights[0], globalLights.size());

    // set remainder as deferred lights
    if (deferredLights.size())
        device->SetDeferredLights(&deferredLights[0], deferredLights.size());
    else
        device->SetDeferredLights(NULL, 0);
}
