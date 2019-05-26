#pragma once
#include "stdafx.h"
#include "RenderAPI/Device.h" // unusually include Device.h in a header, for it's ViewVars

class Device;
class Camera;
class Scene;
class ScenePassCallback;
class ViewLighting;
class DeferredLighting;
class Texture;

class View
{
public:
    View()
        : m_sceneFlags(0)
    {
    }

    virtual ~View()
    {
    }

    void RenderBegin(Device* device, Scene& scene, Camera* camera, const ViewLighting* viewLighting, const int extraSceneFlags);
    void RenderPass(Device* device, Scene& scene, const SceneRenderPass sceneRenderPass);
    void RenderEnd(Device* device, Scene& scene);

protected:
    virtual Camera* OverrideCamera(Camera* camera) { return camera; }

    int m_sceneFlags;
};