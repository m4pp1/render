#include "stdafx.h"
#include "Renderer/Scene/Object/SceneObject.h"
#include "Renderer/Scene/Resources/Resources.h"
#include "Renderer/Scene/SceneRenderPass.h"
#include "Renderer/DebugUtil/Options/SceneOptions.h"
#include "Renderer/DebugUtil/DebugBounds.h"
#include "Renderer/DebugUtil/DebugLocator.h"
#include "Renderer/DebugUtil/DebugText.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Device.h"

SceneObject::SceneObject(const Setup& setup)
    : m_name(setup.name)
    , m_matrix(setup.matrix ? *setup.matrix : glm::identity_matrix())
    , m_sceneRenderPassMask((1 << SceneRenderPass_Opaque) | (1 << SceneRenderPass_Shadow))
    , m_parent(nullptr)
    , m_isClone(false)
    , m_sortKey(0)
    , m_cullDist(std::numeric_limits<float>::max())
    , m_flags(0)
{
}

SceneObject::SceneObject(SceneObject* cloneSource)
    : m_bounds(cloneSource->m_bounds)
    , m_name(cloneSource->m_name)
    , m_matrix(cloneSource->m_matrix)
    , m_sceneRenderPassMask(cloneSource->m_sceneRenderPassMask)
    // m_parent?
    , m_sortKey(cloneSource->m_sortKey)
    , m_isClone(true)
    , m_cullDist(cloneSource->m_cullDist)
    , m_fadeDist(cloneSource->m_fadeDist)
    , m_flags(cloneSource->m_flags)
{
}

SceneObject::~SceneObject()
{
    for (SceneObjectList::iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
    {
        delete *iter;
    }

    ReleaseAllResources();
}

void SceneObject::PostCreate()
{
    std::string fullname;
    GetFullName(fullname);

    #ifdef SCENE_DEBUG
    if (gDebugSceneOptions.SceneObjectVisibleTweak)
        RegisterBool(fullname.c_str(), m_isVisible);
    #endif
}

void SceneObject::GetFullName(std::string& fullname) const
{
    std::vector<const SceneObject*> stack;
    for (const SceneObject* obj = this; obj; obj = obj->m_parent)
        stack.push_back(obj);

    for (std::vector<const SceneObject*>::reverse_iterator iter = stack.rbegin(); iter != stack.rend(); ++iter)
    {
        if (fullname.length())
            fullname.append(".");

        fullname.append((*iter)->GetName());
    }
}

void SceneObject::AddChild(SceneObject* child)
{
    m_children.push_back(child);
    child->m_parent = this;
}

void SceneObject::RemoveChild(SceneObject* child)
{
    m_children.remove(child);
}

// flawed (since dragon mesh uses slashes in object names), but something like this is worth keeping
const SceneObject* SceneObject::GetChildByPath(const char* path) const
{
    const char* slash = strchr(path, '/');
    int length = slash ? (slash - path) : strlen(path);

    for (const SceneObject* child : m_children)
        if (!strncmp(child->m_name.c_str(), path, length))
            if (slash)
                return child->GetChildByPath(slash + 1);
            else
                return child;

    return nullptr;
}

const SceneObject* SceneObject::GetFirstChildOfType(SceneObjectType type) const
{
    if (IsA(type))
        return this;

    for (const SceneObject* child : m_children)
        if (const SceneObject* found = child->GetFirstChildOfType(type))
            return found;

    return nullptr;
}

glm::matrix SceneObject::GetWorldMatrix() const
{
    if (m_parent)
    {
        return glm::mul(m_matrix, m_parent->GetWorldMatrix());
    }
    else
    {
        return m_matrix;
    }
}

void SceneObject::UpdateRecursive(Scene* scene, float dt)
{
    Update(scene, dt);

    for (SceneObjectList::iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
    {
        (*iter)->UpdateRecursive(scene, dt);
    }
}

// TODO: this is quite weird tbh, but we need to have the fade propogate to children of an imported object somehow
void SceneObject::SetCullAndFadeDistances(float cullDist, float fadeDist)
{
    m_cullDist = cullDist;
    m_fadeDist = fadeDist;

    for (SceneObjectList::iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
    {
        (*iter)->SetCullAndFadeDistances(cullDist, fadeDist);
    }
}

bool SceneObject::GatherObjectRenderData(Camera* camera, glm::matrix worldMatrix, ObjectRenderData& data) const
{
    const glm::matrix& cameraView = camera->GetViewMatrix();
    glm::matrix modelView = glm::mul(worldMatrix, cameraView);
    float z = modelView[3].z;

    if (z > m_cullDist)
        return false;

    data.m_worldMatrix = worldMatrix;
    data.m_opacity = (z < m_fadeDist) ? 1.0f : (1.0f - ((z - m_fadeDist) / (m_cullDist - m_fadeDist)));
    return true;
}

void SceneObject::RenderObject(Device* device, const ObjectRenderData& data, const SceneRenderPass sceneRenderPass) const
{
    if (!m_isVisible)
        return;

    #ifdef DEBUG_USE_EVENT_MARKERS
    Device::DebugMarker eventText("object node:");
    eventText.append(m_name.c_str());
    ScopedDebugEvent scope(device, eventText);
    #endif

    #ifdef SCENE_DEBUG
    const glm::matrix& worldMatrix = data.m_worldMatrix;

    glm::vec3 centre = worldMatrix[3];
    if (gDebugSceneOptions.RenderBounds)
    {
        assert(m_bounds.IsInitialised());
        if (!m_bounds.IsNull())
        {
            Bounds worldBounds = m_bounds.Transform(worldMatrix);
            centre = gDebugSceneOptions.RenderAtMax ? worldBounds.GetMax() : worldBounds.CalcCentre();

            DebugBounds::Queue(m_bounds, worldMatrix, true);
        }
    }

    if (gDebugSceneOptions.RenderLocators)
        DebugLocator::Queue(worldMatrix);

    if (gDebugSceneOptions.RenderNames)
        DebugText::Queue3D(m_name.c_str(), centre, glm::vec4(1, 1, 1, 1));
    #endif

    Render(device, data, sceneRenderPass);
}

void SceneObject::AddRefResource(Resource* resource)
{
    assert(resource);

    m_heldResources.push_back(resource);
}

void SceneObject::ReleaseResource(Resource* resource)
{
    assert(resource);

    std::vector<Resource*>::iterator iter = std::find(m_heldResources.begin(), m_heldResources.end(), resource);
    assert(iter != m_heldResources.end());
    m_heldResources.erase(iter);

    Resources::Free(resource);
}

void SceneObject::ReleaseAllResources()
{
    for (Resource* resource : m_heldResources)
    {
        Resources::Free(resource);
    }

    m_heldResources.clear();
}
