#include "stdafx.h"
#include "Scene/Renderer/FrustumCulledSceneRenderer.h"
#include "Scene/SceneVisTest.h"
#include "SceneObject/SceneObject.h"
#include "Camera/Frustum.h"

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
    SceneVisTest sceneVisTest(frustum); // TOOD: tbh SceneVisTest isn't doing much work here, possibly it'll be more useful when using an octree

    for (int pass = 0; pass < num_SceneRenderPass; ++pass)
        m_sceneGatherData.m_pass[pass].m_objects.clear();

    Gather(camera, sceneVisTest, root, DirectX::XMMatrixIdentity());
}

void FrustumCulledSceneRenderer::Gather(Camera* camera, SceneVisTest& sceneVisTest, SceneObject* sceneObject, const DirectX::XMMATRIX& parentMatrix)
{
    DirectX::XMMATRIX worldMatrix = sceneObject->GetLocalMatrix() * parentMatrix;

    if (PassedFrustumTest(sceneObject, worldMatrix, sceneVisTest))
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
        Gather(camera, sceneVisTest, *iter, worldMatrix);
    }
}

bool FrustumCulledSceneRenderer::PassedFrustumTest(SceneObject* sceneObject, const DirectX::XMMATRIX& worldMatrix, const SceneVisTest& visTest) const
{
#if 0 // point: just for proof of concept
    return visTest.IsVisible(worldMatrix.r[3], 0.5f);
#else
    Bounds worldBounds = sceneObject->GetLocalBounds().Transform(worldMatrix);
    return visTest.IsVisible(worldBounds);
#endif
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