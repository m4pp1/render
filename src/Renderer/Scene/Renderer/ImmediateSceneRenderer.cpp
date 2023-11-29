#include "stdafx.h"
#include "Renderer/Scene/Renderer/ImmediateSceneRenderer.h"
#include "Renderer/Scene/Object/SceneObject.h"
#include "RenderAPI/DeviceTimer.h"

void ImmediateSceneRenderer::Init(Camera* camera, SceneObject* root, const int sceneRenderPassCullMask)
{
    // we can ignore sceneRenderPassCullMask as we don't do any culling
    m_root = root;
}

void ImmediateSceneRenderer::RenderPass(Device* device, const SceneRenderPass sceneRenderPass) const
{
    int numDrawn = 0;
    RenderObject(device, m_root, glm::identity_matrix(), sceneRenderPass, numDrawn);

    FrameStatsHelper::Get().AddCullResults(numDrawn, numDrawn);
}

void ImmediateSceneRenderer::RenderObject(Device* device, SceneObject* sceneObject, const glm::matrix& parentMatrix, const SceneRenderPass sceneRenderPass, int& numDrawn) const
{
    glm::matrix worldMatrix = glm::mul(sceneObject->GetLocalMatrix(), parentMatrix);

    if (sceneObject->m_sceneRenderPassMask & (1 << sceneRenderPass))
    {
        ObjectRenderData renderData;
        if (sceneObject->GatherObjectRenderData(device->GetCamera(), worldMatrix, renderData))
            sceneObject->RenderObject(device, renderData, sceneRenderPass);

        numDrawn++;
    }

    for (SceneObject* object : sceneObject->m_children)
    {
        RenderObject(device, object, worldMatrix, sceneRenderPass, numDrawn);
    }
}