#include "stdafx.h"
#include "SceneObject/SceneObject.h"
#include "Scene/SceneVisTest.h"
#include "Device.h"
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

bool SceneObject::IsVisible(const SceneVisTest& visTest, const DirectX::XMMATRIX& worldMatrix) const
{
    #if 0 // point: just for proof of concept
    bool visible = visTest.IsVisible(worldMatrix.r[3], 0.5f);
    #else
    Bounds worldBounds = GetLocalBounds().Transform(worldMatrix);
    bool visible = visTest.IsVisible(worldBounds);
    #endif

    return visible;
}

void SceneObject::RenderRecursive(Device* device, const SceneVisTest& visTest, const DirectX::XMMATRIX& parentMatrix, const int sceneRenderPass)
{
    DirectX::XMMATRIX worldMatrix = m_matrix * parentMatrix;
    bool renderChildren = true;

    if (IsVisible(visTest, worldMatrix))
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

        renderChildren = Render(device, worldMatrix, sceneRenderPass);
    }

    if (renderChildren)
    {
        for (SceneObjectList::iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
        {
            (*iter)->RenderRecursive(device, visTest, worldMatrix, sceneRenderPass);
        }
    }
}