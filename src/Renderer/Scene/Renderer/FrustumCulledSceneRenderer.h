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

    void Init(Camera* camera, SceneObject* root, const int sceneRenderPassCullMask);
    void RenderPass(Device* device, const SceneRenderPass sceneRenderPass) const;

private:
    void Gather(Camera* camera, const int sceneRenderPassCullMask, const Frustum& frustum, SceneObject* sceneObject, const glm::matrix& parentMatrix);
    bool PassedFrustumTest(const Frustum& frustum, SceneObject* sceneObject, const glm::matrix& worldMatrix) const;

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
        void Reset() { m_objects.clear(); m_numCulled = 0; }

        ObjectGatherDataVector m_objects;
        int m_numCulled = 0;
    };

    // all passes
    struct SceneGatherData
    {
        ScenePassGatherData m_pass[num_SceneRenderPass];
    };

    SceneGatherData m_sceneGatherData;
};