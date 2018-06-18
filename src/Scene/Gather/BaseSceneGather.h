#pragma once
#include "stdafx.h"

class Device;
class Camera;
class SceneObject;
enum SceneRenderPass;

class SceneGather
{
public:
    SceneGather() {}

    virtual void Init(Camera* camera, SceneObject* root) {}
    virtual void RenderPass(Device* device, const SceneRenderPass sceneRenderPass) = 0; // could be const function if Render() was const
};