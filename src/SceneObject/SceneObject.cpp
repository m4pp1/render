#include "stdafx.h"
#include "SceneObject/SceneObject.h"
#include "Device.h"
#include "Camera/Frustum.h"
#include "DebugUtil/Locators.h"
#include "DebugUtil/Text.h"
#include "Resources/Resources.h"

const bool SceneObjectDebug_RenderLocators = 0;
const bool SceneObjectDebug_RenderNames = 0;

SceneObject::SceneObject()
    :   m_isClone(false)
    ,   m_parent(NULL)
    ,   m_matrix(DirectX::XMMatrixIdentity())
{
}

SceneObject::SceneObject(SceneObject* cloneSource)
    :   m_isClone(true)
    ,   m_name(cloneSource->m_name)
    ,   m_matrix(cloneSource->m_matrix)
    ,   m_bounds(cloneSource->m_bounds)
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

bool SceneObject::IsVisible(const Frustum* frustum, const DirectX::XMMATRIX& worldMatrix) const
{
    #if 0 // point: just for proof of concept
    bool visible = frustum->Test(worldMatrix.r[3], 0.5f);
    #else
    Bounds worldBounds = GetLocalBounds().Transform(worldMatrix);
    bool visible = frustum->Test(worldBounds);
    #endif

    return visible;
}

// TODO: really this should pass the matrix down as it is called recursively
// this would solve the silly situation we have now where all derived SceneObject types
// are calling GetWorldMatrix() in their Render() function
// and also in the IsVisible() function above
void SceneObject::RenderRecursive(Device* device, const Frustum* frustum, const DirectX::XMMATRIX& parentMatrix, const int sceneRenderPass)
{
    DirectX::XMMATRIX worldMatrix = m_matrix * parentMatrix;

    if (IsVisible(frustum, worldMatrix))
    {
        #ifdef DEBUG_USE_EVENT_MARKERS
        std::string eventText("object node:");
        eventText.append(m_name.c_str());
        ScopedDebugEvent scope(device, eventText.c_str());
        #endif

        if (SceneObjectDebug_RenderLocators)
            Locators::Queue(worldMatrix);

        if (SceneObjectDebug_RenderNames)
            Text::Render3D(m_name.c_str(), worldMatrix.r[3], DirectX::XMFLOAT4(1, 1, 1, 1));

        Render(device, worldMatrix, sceneRenderPass);
    }

    for (SceneObjectList::iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
    {
        (*iter)->RenderRecursive(device, frustum, worldMatrix, sceneRenderPass);
    }
}
