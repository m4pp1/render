#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Pass.h"
#include "Renderer/Scene/Scene.h"
#include "Renderer/View/View.h"
#include "Renderer/View/ViewLighting.h" // reluctant dep, but means we can pass stack data

class ViewLighting;
class Camera;
class Scene;

class SceneRendererPass : public Pass
{
public:
    SceneRendererPass(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, const bool hasSkyBox, const int sceneFlags)
        : Pass(sceneName)
        , m_format(format)
        , m_downscale(downscale)
        , m_depthName(depthName)
        , m_hasSkyBox(hasSkyBox)
        , m_sceneFlags(sceneFlags)
    {
    }

    // there's really no need for all of these to be dynamic, 
    // but since viewLighting is i figured they all might as well be
    // likely most of this can be const'ed
    // beware: only viewLighting pointer is copied, do not pass data on the stack
    void Configure(View* view, Camera* camera, Scene* scene, const ViewLighting& viewLighting)
    {
        m_view = view;
        m_camera = camera;
        m_scene = scene;
        m_viewLighting = viewLighting;
    }

    void Begin(Device* device)
    {
        m_view->RenderBegin(device, *m_scene, m_camera, &m_viewLighting, m_sceneFlags);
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
    ViewLighting m_viewLighting;
    DeviceRenderTargetFormat m_format;
    int m_downscale;
    const char* m_depthName;
    bool m_hasSkyBox;
    int m_sceneFlags;
};
