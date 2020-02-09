#include "stdafx.h"
#include "Renderer/Scene/Renderer/ImmediateSceneRenderer.h"
#include "Renderer/Scene/Object/SceneObject.h"

void ImmediateSceneRenderer::Init(Camera* camera, SceneObject* root)
{
    m_root = root;
}

void ImmediateSceneRenderer::RenderPass(Device* device, const SceneRenderPass sceneRenderPass) const
{
    RenderObject(device, m_root, DirectX::XMMatrixIdentity(), sceneRenderPass);
}

void ImmediateSceneRenderer::RenderObject(Device* device, SceneObject* sceneObject, const DirectX::XMMATRIX& parentMatrix, const SceneRenderPass sceneRenderPass) const
{
    DirectX::XMMATRIX worldMatrix = sceneObject->GetLocalMatrix() * parentMatrix;

    if (sceneObject->m_sceneRenderPassMask & (1 << sceneRenderPass))
    {
        ObjectRenderData renderData;
        if (sceneObject->GatherObjectRenderData(device->GetCamera(), worldMatrix, renderData))
            sceneObject->RenderObject(device, renderData, sceneRenderPass);
    }

    const SceneObject::SceneObjectList& children = sceneObject->m_children;
    for (SceneObject::SceneObjectList::const_iterator iter = children.begin(); iter != children.end(); ++iter)
    {
        RenderObject(device, *iter, worldMatrix, sceneRenderPass);
    }
}