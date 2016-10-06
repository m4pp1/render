#include "stdafx.h"
#include "SceneObject.h"
#include "Device.h"

SceneObject::SceneObject()
    : m_parent(NULL)
{
    DirectX::XMStoreFloat4x4(&m_matrix, DirectX::XMMatrixIdentity());
}

SceneObject::~SceneObject()
{
    for (SceneObjectList::iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
    {
        delete *iter;
    }
}

DirectX::XMFLOAT4X4 SceneObject::GetWorldMatrix() const
{
    if (m_parent)
    {
        DirectX::XMFLOAT4X4 matrix;

        const DirectX::XMFLOAT4X4& parentMatrix = m_parent->GetWorldMatrix();
        DirectX::XMMATRIX dxParentMatrix = DirectX::XMLoadFloat4x4(&parentMatrix);
        DirectX::XMMATRIX dxLocalMatrix = DirectX::XMLoadFloat4x4(&m_matrix);
        DirectX::XMStoreFloat4x4(&matrix, dxParentMatrix * dxLocalMatrix);

        return matrix;
    }
    else
    {
        return m_matrix;
    }
}

void SceneObject::RenderRecursive(Device* device)
{
    DirectX::XMFLOAT4X4 matrix = GetWorldMatrix();
    device->SetPerObjectConstants(matrix);

    Render(device);

    for (SceneObjectList::iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
    {
        (*iter)->RenderRecursive(device);
    }
}
