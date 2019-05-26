#pragma once
#include "stdafx.h"
#include "Renderer/PostProcess/Base/PostProcess.h"
#include "Renderer/Scene/Scene.h"
#include "Renderer/View/View.h"

class ViewLighting;
class Camera;
class Scene;

class ScenePostProcess : public PostProcess
{
public:
    ScenePostProcess(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, const bool hasSkyBox, const bool isDeferred)
        : PostProcess(sceneName)
        , m_format(format)
        , m_downscale(downscale)
        , m_depthName(depthName)
        , m_hasSkyBox(hasSkyBox)
        , m_isDeferred(isDeferred)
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

    void Begin(Device* device)
    {
        m_view->RenderBegin(device, *m_scene, m_camera, m_viewLighting, m_isDeferred);
    }

    void End(Device* device)
    {
        m_view->RenderEnd(device, *m_scene);
    }

protected:
    void RenderScene(Device* device, SceneRenderPass sceneRenderPass)
    {
        m_view->RenderPass(device, *m_scene, sceneRenderPass);
    }

    View* m_view;
    Camera* m_camera;
    Scene* m_scene;
    ViewLighting* m_viewLighting;
    DeviceRenderTargetFormat m_format;
    int m_downscale;
    const char* m_depthName;
    bool m_hasSkyBox;
    bool m_isDeferred;
};
