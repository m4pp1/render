#include "stdafx.h"
#include "SceneObject.h"
#include "Device.h"
#include "DebugUtil/Locators.h"
#include "DebugUtil/Text.h"

SceneObject::SceneObject()
    :   m_parent(NULL)
    ,   m_matrix(DirectX::XMMatrixIdentity())
{
}

SceneObject::~SceneObject()
{
    for (SceneObjectList::iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
    {
        delete *iter;
    }
}

DirectX::XMMATRIX SceneObject::GetWorldMatrix() const
{
    if (m_parent)
    {
        //return m_parent->GetWorldMatrix() * m_matrix;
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
    //Locators::Render(GetWorldMatrix());
    //Text::Render3D(m_name.c_str(), GetWorldMatrix().r[3], DirectX::XMFLOAT4(1, 1, 1, 1));
    Render(device);

    for (SceneObjectList::iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
    {
        (*iter)->RenderRecursive(device);
    }
}
