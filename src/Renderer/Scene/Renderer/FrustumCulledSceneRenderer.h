// more complex SceneRenderer: queues rendering so we can frustum test it and ultimately apply sorting
#pragma once
#include "stdafx.h"
#include "Renderer/Scene/Renderer/SceneRenderer.h"
#include "Renderer/Scene/Object/SceneObject.h" // for SceneObjectSortKey
#include "Renderer/Scene/SceneRenderPass.h"
#include "RenderAPI/Device.h"

class SceneObject;
class Frustum;

class FrustumCulledSceneRenderer : public SceneRenderer
{
public:
    FrustumCulledSceneRenderer();

    void Init(Camera* camera, SceneObject* root);
    void RenderPass(Device* device, const SceneRenderPass sceneRenderPass) const;

private:
    void Gather(Camera* camera, const Frustum& frustum, SceneObject* sceneObject, const DirectX::XMMATRIX& parentMatrix);
    bool PassedFrustumTest(const Frustum& frustum, SceneObject* sceneObject, const DirectX::XMMATRIX& worldMatrix) const;

private:
    enum ECullTest
    {
        ECullTest_Point,
        ECullTest_BoundBox,
    };

    static const ECullTest m_cullTest = ECullTest_BoundBox;

private:
    // data for one SceneObject
    struct SceneObjectGatherData
    {
        SceneObjectSortKey  m_sortKey;
        SceneObject*        m_sceneObject;
        ObjectRenderData    m_renderData;
    };
    typedef std::vector<SceneObjectGatherData> ObjectGatherDataVector;

    // data for one pass
    struct ScenePassGatherData
    {
        ObjectGatherDataVector m_objects;
    };

    // all passes
    struct SceneGatherData
    {
        ScenePassGatherData m_pass[num_SceneRenderPass];
    };

    SceneGatherData m_sceneGatherData;
};