#pragma once
#include "stdafx.h"
#include "Scene/Gather/BaseSceneGather.h"
#include "Scene/SceneRenderPass.h"
#include "Device.h"

class SceneObject;
class SceneVisTest;

// data for one SceneObject
struct SceneObjectGatherData
{
    SceneObject*        m_sceneObject;
    ObjectRenderData    m_renderData;
    // TODO: sort key goes here (or possibly in ObjectRenderData)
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

class FrustumCulledSceneGather : public SceneGather
{
public:
    FrustumCulledSceneGather() {}

    void Init(Camera* camera, SceneObject* root);
    void RenderPass(Device* device, const SceneRenderPass sceneRenderPass);

private:
    void Gather(Camera* camera, SceneVisTest& sceneVisTest, SceneObject* sceneObject, const DirectX::XMMATRIX& parentMatrix);
    
    bool PassedFrustumTest(SceneObject* sceneObject, const DirectX::XMMATRIX& worldMatrix, const SceneVisTest& visTest);
    bool PassedCullTest(SceneObject* sceneObject, const DirectX::XMMATRIX& worldMatrix, Camera* camera, float& opacity);

    SceneGatherData m_sceneGatherData;
};