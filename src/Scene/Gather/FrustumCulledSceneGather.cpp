#include "stdafx.h"
#include "Scene/Gather/FrustumCulledSceneGather.h"
#include "Scene/SceneVisTest.h"
#include "SceneObject/SceneObject.h"
#include "Camera/Frustum.h"

void FrustumCulledSceneGather::Init(Camera* camera, SceneObject* root)
{
    Frustum frustum(*camera);
    SceneVisTest sceneVisTest(frustum); // TOOD: tbh SceneVisTest isn't doing much work here, possibly it'll be more useful when using an octree

    for (int pass = 0; pass < num_SceneRenderPass; ++pass)
        m_sceneGatherData.m_pass[pass].m_objects.clear();

    Gather(camera, sceneVisTest, root, DirectX::XMMatrixIdentity());
}

void FrustumCulledSceneGather::Gather(Camera* camera, SceneVisTest& sceneVisTest, SceneObject* sceneObject, const DirectX::XMMATRIX& parentMatrix)
{
    // build world matrix
    DirectX::XMMATRIX worldMatrix = sceneObject->GetLocalMatrix() * parentMatrix;

    bool passedFrustumTest = PassedFrustumTest(sceneObject, worldMatrix, sceneVisTest);

    float opacity;
    bool passedCullTest = PassedCullTest(sceneObject, worldMatrix, camera, opacity);

    if (passedFrustumTest && passedCullTest)
    {
        // add to gatherData.m_pass[pass].m_objects[]
        SceneObjectGatherData objectGatherData;
        objectGatherData.m_sceneObject = sceneObject;
        objectGatherData.m_renderData.m_worldMatrix = worldMatrix;
        objectGatherData.m_renderData.m_opacity = opacity;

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

    // TODO: can we make the visitor code common somehow?
    SceneObject::SceneObjectList children = sceneObject->m_children;
    for (SceneObject::SceneObjectList::iterator iter = children.begin(); iter != children.end(); ++iter)
    {
        Gather(camera, sceneVisTest, *iter, worldMatrix);
    }
}

bool FrustumCulledSceneGather::PassedFrustumTest(SceneObject* sceneObject, const DirectX::XMMATRIX& worldMatrix, const SceneVisTest& visTest)
{
#if 0 // point: just for proof of concept
    return visTest.IsVisible(worldMatrix.r[3], 0.5f);
#else
    Bounds worldBounds = sceneObject->GetLocalBounds().Transform(worldMatrix);
    return visTest.IsVisible(worldBounds);
#endif
}

// TODO: this fade calculation should move to SceneObject and be reused by NullSceneGather
bool FrustumCulledSceneGather::PassedCullTest(SceneObject* sceneObject, const DirectX::XMMATRIX& worldMatrix, Camera* camera, float& opacity)
{
    const DirectX::XMMATRIX& cameraView = camera->GetViewMatrix();
    DirectX::XMMATRIX modelView = worldMatrix * cameraView;
    float z = DirectX::XMVectorGetZ(modelView.r[3]);

    const float cullDist = sceneObject->m_cullDist;
    const float fadeDist = sceneObject->m_fadeDist;

    if (z > cullDist)
        return false;

    opacity = (z < fadeDist) ? 1.0f : (1.0f - ((z - fadeDist) / (cullDist - fadeDist)));
    return true;
}

void FrustumCulledSceneGather::RenderPass(Device* device, const SceneRenderPass sceneRenderPass)
{
    const ScenePassGatherData& passGatherData = m_sceneGatherData.m_pass[sceneRenderPass];

    for (ObjectGatherDataVector::const_iterator iter = passGatherData.m_objects.begin(); iter != passGatherData.m_objects.end(); ++iter)
    {
        const SceneObjectGatherData& data = *iter;

        data.m_sceneObject->RenderObject(device, data.m_renderData, sceneRenderPass);
    }
}