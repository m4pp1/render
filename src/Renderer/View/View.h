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
    {
        m_viewVars.m_isClippingPass = false;
    }

    virtual ~View()
    {
    }

    virtual void RenderBegin(Device* device, Scene& scene, Camera* camera, const ViewLighting* viewLighting, const bool isDeferredView);
    void RenderPass(Device* device, Scene& scene, SceneRenderPass sceneRenderPass);
    void RenderEnd(Device* device, Scene& scene);

protected:
    Device::ViewVars m_viewVars;
};