#pragma once
#include "stdafx.h"
#include "RenderAPI/Core/PostProcess/PostProcess.h"
#include "Renderer/View/View.h"

class ViewLighting;
class Camera;
class Scene;

class SceneRenderPostProcess : public PostProcess
{
public:
    SceneRenderPostProcess(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName)
        : PostProcess(sceneName)
        , m_format(format)
        , m_downscale(downscale)
        , m_depthName(depthName)
    {
    }

    // there's really no need for all of these to be dynamic, 
    // but since viewLighting is i figured they all might as well be
    // likely most of this can be const'ed
    void Configure(View* view, Camera* camera, Scene* scene, ViewLighting* viewLighting)
    {
        m_view = view;
        m_camera = camera;
        m_scene = scene;
        m_viewLighting = viewLighting;
    }

protected:
    void Render(Device* device, Material* material, const int callbackID)
    {
        m_view->Render(device, m_camera, *m_scene, *m_viewLighting);
    }

protected:
    View* m_view;
    Camera* m_camera;
    Scene* m_scene;
    ViewLighting* m_viewLighting;
    DeviceRenderTargetFormat m_format;
    int m_downscale;
    const char* m_depthName;
};
