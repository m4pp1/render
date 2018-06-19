#include "stdafx.h"
#include "Scene/Gather/ImmediateSceneGather.h"
#include "SceneObject/SceneObject.h"

void ImmediateSceneGather::Init(Camera* camera, SceneObject* root)
{
    m_root = root;
}

void ImmediateSceneGather::RenderPass(Device* device, const SceneRenderPass sceneRenderPass)
{
    RenderObject(device, m_root, DirectX::XMMatrixIdentity(), sceneRenderPass);
}

void ImmediateSceneGather::RenderObject(Device* device, SceneObject* sceneObject, const DirectX::XMMATRIX& parentMatrix, const SceneRenderPass sceneRenderPass) const
{
    DirectX::XMMATRIX worldMatrix = sceneObject->GetLocalMatrix() * parentMatrix;

    if (sceneObject->m_sceneRenderPassMask & (1 << sceneRenderPass))
    {
        ObjectRenderData renderData;
        if (sceneObject->GatherObjectRenderData(device->GetCamera(), worldMatrix, renderData))
            sceneObject->RenderObject(device, renderData, sceneRenderPass);
    }

    SceneObject::SceneObjectList children = sceneObject->m_children;
    for (SceneObject::SceneObjectList::iterator iter = children.begin(); iter != children.end(); ++iter)
    {
        RenderObject(device, *iter, worldMatrix, sceneRenderPass);
    }
}