// by abstracting this we can optionally avoid list maintenence
#pragma once
#include "stdafx.h"

class Device;
class Camera;
class SceneObject;
enum SceneRenderPass : int;

class SceneRenderer
{
public:
    SceneRenderer() {}
    virtual ~SceneRenderer() {}

    virtual void Init(Camera* camera, SceneObject* root, const int sceneRenderPassCullMask) {}
    virtual void RenderPass(Device* device, const SceneRenderPass sceneRenderPass) const = 0;
};