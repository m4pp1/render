#include "stdafx.h"
#include "Renderer/Scene/Object/SceneObject.h"
#include "Renderer/Scene/SceneRenderPass.h"
#include "Renderer/Scene/Resources/Resources.h"
#include "Renderer/DebugUtil/DebugLocator.h"
#include "Renderer/DebugUtil/DebugText.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Device.h"

const bool SceneObjectDebug_RenderLocators = 0;
const bool SceneObjectDebug_RenderNames = 0;

SceneObject::SceneObject()
    : m_matrix(DirectX::XMMatrixIdentity())
    , m_sceneRenderPassMask(1 << SceneRenderPass_Opaque)
    , m_parent(nullptr)
    , m_isClone(false)
    , m_sortKey(0)
    , m_cullDist(std::numeric_limits<float>::max())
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
{
}

SceneObject::~SceneObject()
{
    for (SceneObjectList::iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
    {
        delete *iter;
    }
}

void SceneObject::AddChild(SceneObject* child)
{
    m_children.push_back(child);
    child->SetParent(this);
}

void SceneObject::RemoveChild(SceneObject* child)
{
    m_children.remove(child);
}

DirectX::XMMATRIX SceneObject::GetWorldMatrix() const
{
    if (m_parent)
    {
        return m_matrix * m_parent->GetWorldMatrix();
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

bool SceneObject::GatherObjectRenderData(Camera* camera, DirectX::XMMATRIX worldMatrix, ObjectRenderData& data) const
{
    const DirectX::XMMATRIX& cameraView = (DirectX::XMMATRIX&)camera->GetViewMatrix();
    DirectX::XMMATRIX modelView = worldMatrix * cameraView;
    float z = DirectX::XMVectorGetZ(modelView.r[3]);

    if (z > m_cullDist)
        return false;

    data.m_worldMatrix = (glm::matrix&)worldMatrix;
    data.m_opacity = (z < m_fadeDist) ? 1.0f : (1.0f - ((z - m_fadeDist) / (m_cullDist - m_fadeDist)));
    return true;
}

void SceneObject::RenderObject(Device* device, const ObjectRenderData& data, const SceneRenderPass sceneRenderPass) const
{
    const DirectX::XMMATRIX& worldMatrix = (const DirectX::XMMATRIX&)data.m_worldMatrix;

    #ifdef DEBUG_USE_EVENT_MARKERS
    Device::DebugMarker eventText("object node:");
    eventText.append(m_name.c_str());
    ScopedDebugEvent scope(device, eventText);
    #endif

    if (SceneObjectDebug_RenderLocators)
        DebugLocator::Queue(worldMatrix);

    if (SceneObjectDebug_RenderNames)
        DebugText::Render3D(m_name.c_str(), worldMatrix.r[3], DirectX::XMFLOAT4(1, 1, 1, 1));

    Render(device, data, sceneRenderPass);
}