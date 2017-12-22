#pragma once
#include "stdafx.h"

class Device;
class Camera;
class Scene;
class ViewLighting;
class DeferredLighting;
class Texture;

class View
{
public:
    View()
        : m_name(NULL)
    {
    }

    virtual ~View()
    {
    }

    void SetViewName(const char* passName)
    {
        m_name = passName;
    }

    void Render(Device* device, Camera* camera, Scene& scene, const ViewLighting& viewLighting, bool isClippingPass, DeferredLighting* deferredLighting = NULL, Texture* depthStencilTexture = NULL);
    void PostRender(Device* device, Scene& scene, Texture* overrideRenderTarget = NULL, Texture* overrideDepthStencil = NULL);

private:
    const char* m_name;
};