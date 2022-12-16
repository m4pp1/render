#include "stdafx.h"
#include "Renderer/Scene/Scene.h"
#include "Renderer/Scene/SceneRenderPass.h"
#include "Renderer/Scene/Resources/Resources.h"
#include "Renderer/Scene/Renderer/SceneRenderer.h"
#include "Renderer/View/ViewLighting.h"
#include "Renderer/DebugUtil/DebugText.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "System/Log.h"

const bool SceneDebug_CreateMultipleInstances = 0;
const bool SceneDebug_DumpOnLoad = 0;

int Scene::sm_sceneFlags = 0;

Scene::Scene(SceneRenderer* renderer)
    :   m_root(new SceneObject)
    ,   m_sceneRenderer(renderer)
{
    m_root->SetName("root");
    m_root->SetNullBounds();
}

Scene::~Scene()
{
    delete m_sceneRenderer;
    delete m_root;
}

void Scene::Update(float dt)
{
    m_gatheredLights.clear();

    m_root->UpdateRecursive(this, dt);
}

void Scene::RenderBegin(Device* device, const int sceneFlags)
{
    sm_sceneFlags = sceneFlags;

    // build culling object (ultimately could be octree etc)
    Camera* camera = device->GetCamera();
    m_sceneRenderer->Init(camera, m_root);
}

void Scene::RenderPass(Device* device, const SceneRenderPass sceneRenderPass) const
{
    //ScopedDebugEvent scope(device, GetSceneRenderPassName(sceneRenderPass));

    device->BeginScenePass(sceneRenderPass);

    m_sceneRenderer->RenderPass(device, sceneRenderPass);

    device->EndScenePass();
}

void Scene::RenderEnd(Device* device)
{
    sm_sceneFlags = 0;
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

    const float scale = params.GetScale();
    glm::matrix scaleMatrix = glm::scale(glm::vec3(scale));

    size_t numInstancesToLoad = SceneDebug_CreateMultipleInstances ? 2 : 1;
    for(size_t i = 0; i < numInstancesToLoad; i++)
    {
        SceneObject* instance = Resources::CreateInstance(resource);
        parent->AddChild(instance);

        if (!ret)
            ret = instance; // obviously this will only return the first for SceneDebug_CreateMultipleInstances

        glm::matrix matrix = glm::mul(scaleMatrix, instance->GetLocalMatrix());

        if (SceneDebug_CreateMultipleInstances)
            matrix = glm::translate(matrix, glm::vec3(float(i) * 10.0f, 0, 0));

        instance->SetLocalMatrix(matrix);

        if (SceneDebug_DumpOnLoad)
            SceneDump::Recurse(instance, 0);
    }

    return ret;
}

Bounds Scene::CalcBounds() const
{
    struct Foo
    {
        static void UnionBounding(SceneObject* sceneObject, const glm::matrix& parentMatrix, Bounds& sceneBounds)
        {
            // transform matrix for this object
            glm::matrix matrix = glm::mul(sceneObject->GetLocalMatrix(), parentMatrix);

            // validate bounds
            const Bounds& sceneObjectLocalBounds = sceneObject->GetLocalBounds();
            assert(sceneObjectLocalBounds.IsInitialised());
            if (sceneObjectLocalBounds.IsNull() == false)
            {
                // transform bounds for this object
                Bounds objectWorldBounds = sceneObject->GetLocalBounds().Transform((glm::matrix&)matrix);

                // update scene bounds
                sceneBounds.Union(objectWorldBounds);
            }

            // recurse
            const SceneObject::SceneObjectList& children = sceneObject->GetChildren();
            for (SceneObject::SceneObjectList::const_iterator iter = children.begin(); iter != children.end(); ++iter)
            {
                UnionBounding(*iter, matrix, sceneBounds);
            }
        }
    };

    Bounds bounds;
    Foo::UnionBounding(m_root, glm::identity_matrix(), bounds);
    return bounds;
}

// note: this is (currently) non-const, as it corrupts m_gatheredLights
// so avoid calling it more than once after the Update()
void Scene::ApplySceneLightsToViewLighting(const LightingConfig& lightingConfig, ViewLighting& viewLighting)
{
    // if the scene has SceneLightObjects, let them override the default ViewLighting
    if (m_gatheredLights.size())
    {
        // we need to rework the scenes we've given into something which is compatible with the supplied LightingConfig,
        // overflowing anything else into deferredLights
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
            dummy.m_colour = glm::vec3(0, 0, 0);
            dummy.m_radius = 0;
            dummy.m_isPoint = false;
            globalLights.push_back(dummy);
        }

        // fill remaining point lights with black
        for (; numPointLightsRemaining; --numPointLightsRemaining)
        {
            Light dummy;
            dummy.m_colour = glm::vec3(0, 0, 0);
            dummy.m_isPoint = true;
            globalLights.push_back(dummy);
        }

        // set global lights
        viewLighting.SetGlobalLights(glm::vec3(0, 0, 0), &globalLights[0], globalLights.size());

        // set remainder as deferred lights
        viewLighting.SetDeferredLights(&deferredLights[0], deferredLights.size());
    }
}
