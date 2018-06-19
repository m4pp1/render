#pragma once
#include "stdafx.h"
#include "Scene/Gather/BaseSceneGather.h"
#include "SceneObject/SceneObject.h"
#include "Device.h"

class ImmediateSceneGather : public SceneGather
{
public:
    ImmediateSceneGather() {}

    void Init(Camera* camera, SceneObject* root);
    void RenderPass(Device* device, const SceneRenderPass sceneRenderPass);

private:
    void RenderObject(Device* device, SceneObject* sceneObject, const DirectX::XMMATRIX& parentMatrix, const SceneRenderPass sceneRenderPass) const;

private:
    SceneObject* m_root;
};