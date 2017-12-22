#pragma once
#include "stdafx.h"
#include "View/View.h"

class Device;
class Landscape;
class LightingConfig;

class ReflectedView : View
{
public:
    ReflectedView(Device* device, Landscape* landscape, const LightingConfig& lightingConfig);
    virtual ~ReflectedView();

    virtual void Render(Device* device, Camera* defaultCamera, Scene& scene, ViewLighting& viewLighting);

private:
    void UpdateCamera(Camera* defaultCamera);

    Landscape* m_landscape;
    DeferredLighting* m_deferredLighting;
    Texture* m_renderTarget;
    Texture* m_depthStencil;
    Camera* m_camera;
};
