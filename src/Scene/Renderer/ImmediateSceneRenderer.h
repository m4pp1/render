#pragma once
#include "stdafx.h"
#include "Scene/Renderer/BaseSceneRenderer.h"
#include "SceneObject/SceneObject.h"
#include "Device.h"

class ImmediateSceneRenderer : public SceneRenderer
{
public:
    ImmediateSceneRenderer() {}

    void Init(Camera* camera, SceneObject* root);
    void RenderPass(Device* device, const SceneRenderPass sceneRenderPass);

private:
    void RenderObject(Device* device, SceneObject* sceneObject, const DirectX::XMMATRIX& parentMatrix, const SceneRenderPass sceneRenderPass) const;

private:
    SceneObject* m_root;
};