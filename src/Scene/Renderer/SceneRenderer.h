// by abstracting this we can optionally avoid list maintenence
#pragma once
#include "stdafx.h"

class Device;
class Camera;
class SceneObject;
enum SceneRenderPass;

class SceneRenderer
{
public:
    SceneRenderer() {}

    virtual void Init(Camera* camera, SceneObject* root) {}
    virtual void RenderPass(Device* device, const SceneRenderPass sceneRenderPass) = 0; // could be const function if Render() was const
};