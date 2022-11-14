#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Pass.h"
#include "Renderer/Scene/Scene.h"
#include "Renderer/View/View.h"
#include "Renderer/View/ViewLighting.h" // reluctant dep, but means we can pass stack data

class ViewLighting;
class Camera;
class Scene;

constexpr int SceneRendererFlags_HasSkyBox    = 0x0001;
constexpr int SceneRendererFlags_RunInitables = 0x0002;

class SceneRendererPass : public Pass
{
public:
    SceneRendererPass(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, const int sceneRendererFlags, const int sceneFlags)
        : Pass(sceneName)
        , m_format(format)
        , m_downscale(downscale)
        , m_depthName(depthName)
        , m_sceneRendererFlags(sceneRendererFlags)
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

    // normally we'll begin a pass, call RenderScene() per sub-pass [all with the same 'view' setup], then end it.
    // shadow passes work slightly differently as the view is changing per sub-pass
    void Begin(Device* device)
    {
        BeginView(device);
    }

    void End(Device* device)
    {
        EndView(device);
    }

protected:
    void BeginView(Device* device)
    {
        bool runInitables = (m_sceneRendererFlags & SceneRendererFlags_RunInitables) != 0;
        m_view->RenderBegin(device, *m_scene, m_camera, &m_viewLighting, m_sceneFlags, runInitables);
    }

    void RenderScene(Device* device, SceneRenderPass sceneRenderPass)
    {
        m_view->RenderPass(device, *m_scene, sceneRenderPass);
    }

    void EndView(Device* device)
    {
        m_view->RenderEnd(device, *m_scene);
    }

    bool HasSkyBox() const { return (m_sceneRendererFlags & SceneRendererFlags_HasSkyBox) != 0; }

    View* m_view;
    Camera* m_camera;
    Scene* m_scene;
    ViewLighting m_viewLighting;
    DeviceRenderTargetFormat m_format;
    int m_downscale;
    const char* m_depthName;
    int m_sceneRendererFlags;
    int m_sceneFlags;
};
