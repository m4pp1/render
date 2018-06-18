#include "stdafx.h"
#include "Scene/Gather/NullSceneGather.h"
#include "SceneObject/SceneObject.h"

void NullSceneGather::Init(Camera* camera, SceneObject* root)
{
    m_root = root;
}

void NullSceneGather::RenderPass(Device* device, const SceneRenderPass sceneRenderPass)
{
    RenderObject(device, m_root, DirectX::XMMatrixIdentity(), sceneRenderPass);
}

void NullSceneGather::RenderObject(Device* device, SceneObject* sceneObject, const DirectX::XMMATRIX& parentMatrix, const SceneRenderPass sceneRenderPass) const
{
    DirectX::XMMATRIX worldMatrix = sceneObject->GetLocalMatrix() * parentMatrix;

    if (sceneObject->m_sceneRenderPassMask & (1 << sceneRenderPass))
    {
        // tbh we should probably still build the ObjectRenderData from within SceneObject
        ObjectRenderData renderData;
        renderData.m_worldMatrix = worldMatrix;
        renderData.m_opacity = 1.0f;

        sceneObject->RenderObject(device, renderData, sceneRenderPass);
    }

    SceneObject::SceneObjectList children = sceneObject->m_children;
    for (SceneObject::SceneObjectList::iterator iter = children.begin(); iter != children.end(); ++iter)
    {
        RenderObject(device, *iter, worldMatrix, sceneRenderPass);
    }
}