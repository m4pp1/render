#include "stdafx.h"
#include "Renderer/Scene/Renderer/FrustumCulledSceneRenderer.h"
#include "Renderer/Scene/Object/SceneObject.h"
#include "Renderer/DebugUtil/DebugSphere.h"
#include "RenderAPI/Core/Camera/Frustum.h"

const bool DebugRender_Bounds = false;

// try to avoid dynamic allocation
const size_t ReservedObjects = 1024;

FrustumCulledSceneRenderer::FrustumCulledSceneRenderer()
{
    for (int pass = 0; pass < num_SceneRenderPass; ++pass)
        m_sceneGatherData.m_pass[pass].m_objects.reserve(ReservedObjects);
}

void FrustumCulledSceneRenderer::Init(Camera* camera, SceneObject* root)
{
    Frustum frustum(*camera);

    for (int pass = 0; pass < num_SceneRenderPass; ++pass)
        m_sceneGatherData.m_pass[pass].m_objects.clear();

    Gather(camera, frustum, root, DirectX::XMMatrixIdentity());
}

void FrustumCulledSceneRenderer::Gather(Camera* camera, const Frustum& frustum, SceneObject* sceneObject, const DirectX::XMMATRIX& parentMatrix)
{
    DirectX::XMMATRIX worldMatrix = sceneObject->GetLocalMatrix() * parentMatrix;

    if (PassedFrustumTest(frustum, sceneObject, worldMatrix))
    {
        SceneObjectGatherData objectGatherData;

        objectGatherData.m_sceneObject = sceneObject;
        if (sceneObject->GatherObjectRenderData(camera, worldMatrix, objectGatherData.m_renderData))
        {
            const int objectPassMask = sceneObject->m_sceneRenderPassMask;
            for (int pass = 0, testPassMask = 1; pass < num_SceneRenderPass; ++pass, testPassMask <<= 1)
            {
                if (objectPassMask & testPassMask)
                {
                    ScenePassGatherData& passGatherData = m_sceneGatherData.m_pass[pass];
                    passGatherData.m_objects.push_back(objectGatherData);
                }
            }
        }
    }

    // TODO: can we make the visitor code common somehow?
    SceneObject::SceneObjectList children = sceneObject->m_children;
    for (SceneObject::SceneObjectList::iterator iter = children.begin(); iter != children.end(); ++iter)
    {
        Gather(camera, frustum, *iter, worldMatrix);
    }
}

bool FrustumCulledSceneRenderer::PassedFrustumTest(const Frustum& frustum, SceneObject* sceneObject, const DirectX::XMMATRIX& worldMatrix) const
{
    switch (m_cullTest)
    {
    case ECullTest_Point:
        if (DebugRender_Bounds)
            DebugSphere::Queue(worldMatrix.r[3], 0.5f, true);

        return frustum.Test(worldMatrix.r[3], 0.5f);

    case ECullTest_BoundBox:
        Bounds worldBounds = sceneObject->GetLocalBounds().Transform(worldMatrix);
        return frustum.Test(worldBounds);
    }

    return true;
}

void FrustumCulledSceneRenderer::RenderPass(Device* device, const SceneRenderPass sceneRenderPass) const
{
    const ScenePassGatherData& passGatherData = m_sceneGatherData.m_pass[sceneRenderPass];

    for (ObjectGatherDataVector::const_iterator iter = passGatherData.m_objects.begin(); iter != passGatherData.m_objects.end(); ++iter)
    {
        const SceneObjectGatherData& data = *iter;

        data.m_sceneObject->RenderObject(device, data.m_renderData, sceneRenderPass);
    }
}