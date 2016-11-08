#include "stdafx.h"
#include "SceneObject/SceneObject.h"
#include "SceneObject/SceneObjectTypeRegistry.h"
#include "Device.h"
#include "DebugUtil/Locators.h"
#include "DebugUtil/Text.h"
#include "Resources/Resources.h"

const bool SceneObjectDebug_RenderLocators = 0;
const bool SceneObjectDebug_RenderNames = 0;

SceneObject::SceneObject(SceneObjectType sceneObjectType)
    :   m_cloneType(CloneType_None)
    ,   m_sceneObjectType(sceneObjectType)
    ,   m_parent(NULL)
    ,   m_matrix(DirectX::XMMatrixIdentity())
{
}

SceneObject::SceneObject(SceneObject* cloneSource)
    :   m_cloneType(CloneType_Child)
    ,   m_sceneObjectType(cloneSource->m_sceneObjectType)
    ,   m_name(cloneSource->m_name)
    ,   m_matrix(cloneSource->m_matrix)
    ,   m_bounds(cloneSource->m_bounds)
{
}

SceneObject::~SceneObject()
{
    if (m_cloneType == CloneType_Root)
        Resources::ReleaseInstance(this);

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

void SceneObject::UpdateRecursive(float dt)
{
    Update(dt);

    for (SceneObjectList::iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
    {
        (*iter)->UpdateRecursive(dt);
    }
}

void SceneObject::RenderRecursive(Device* device)
{
    #ifdef DEBUG_USE_EVENT_MARKERS
    std::string eventText("object node:");
    eventText.append(m_name.c_str());
    ScopedDebugEvent scope(device, eventText.c_str());
    #endif

    if (SceneObjectDebug_RenderLocators)
        Locators::Render(GetWorldMatrix());

    if (SceneObjectDebug_RenderNames)
        Text::Render3D(m_name.c_str(), GetWorldMatrix().r[3], DirectX::XMFLOAT4(1, 1, 1, 1));

    Render(device);

    for (SceneObjectList::iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
    {
        (*iter)->RenderRecursive(device);
    }
}
