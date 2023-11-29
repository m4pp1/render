// simple SceneRenderer: calls RenderObject() immediately on objects whic match the pass
#pragma once
#include "stdafx.h"
#include "Renderer/Scene/Renderer/SceneRenderer.h"
#include "Renderer/Scene/Object/SceneObject.h"
#include "RenderAPI/Device.h"

class ImmediateSceneRenderer : public SceneRenderer
{
public:
    ImmediateSceneRenderer() {}

    void Init(Camera* camera, SceneObject* root, const int sceneRenderPassCullMask);
    void RenderPass(Device* device, const SceneRenderPass sceneRenderPass) const;

private:
    void RenderObject(Device* device, SceneObject* sceneObject, const glm::matrix& parentMatrix, const SceneRenderPass sceneRenderPass, int& numDrawn) const;

private:
    SceneObject* m_root;
};