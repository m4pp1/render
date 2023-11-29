#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Base/GraphNode.h"
#include "Renderer/Scene/Scene.h"
#include "Renderer/View/View.h"
#include "Renderer/View/ViewLighting.h" // reluctant dep, but means we can pass stack data
#include "RenderAPI/DeviceTypes.h"

class ViewLighting;
class Camera;
class Scene;

namespace GraphBuilder2
{
    enum class ResourceHandle;
    enum class Scene;
    class Scale;
}

constexpr int SceneRendererFlags_HasSkyBox    = 0x0001;
constexpr int SceneRendererFlags_RunInitables = 0x0002;
constexpr int SceneRendererFlags_SetViewPerSubPass = 0x0004;

class SceneGraphNode : public GraphNode
{
public:
    static constexpr const char* DefaultDepthTarget = nullptr; // pass in depthName to indicate 'use default depth', else will be the name of a depth target to create

    SceneGraphNode(
        const char* sceneName, GraphBuilder2::Scene scene, 
        DeviceRenderTargetFormat format, int downscale, const char* depthName, 
        const int sceneRendererFlags, const int sceneFlags, const int scenePassCullMask)
        : GraphNode(sceneName)
        , m_renderGraphScene(scene)
        , m_format(format)
        , m_downscale(downscale)
        , m_depthName(depthName)
        , m_sceneRendererFlags(sceneRendererFlags)
        , m_sceneFlags(sceneFlags)
        , m_scenePassCullMask(scenePassCullMask)
    {
        m_setViewPerSubPass = ((sceneRendererFlags & SceneRendererFlags_SetViewPerSubPass) != 0);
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
    // if m_setViewPerSubPass is set, we'll call per sub-pass (eg. shadow passes, where the camera is changing per subpass))
    void Begin(Device* device) override
    {
        if (!m_setViewPerSubPass)
            BeginView(device);
    }

    void End(Device* device) override
    {
        if (!m_setViewPerSubPass)
            EndView(device);
    }

private:
    void BeginView(Device* device)
    {
        bool runInitables = (m_sceneRendererFlags & SceneRendererFlags_RunInitables) != 0;
        m_view->RenderBegin(device, *m_scene, m_camera, &m_viewLighting, m_sceneFlags, runInitables, m_scenePassCullMask);
    }

    void EndView(Device* device)
    {
        m_view->RenderEnd(device, *m_scene);
    }

protected:
    void RenderScene(Device* device, SceneRenderPass sceneRenderPass)
    {
        assertm((1 << sceneRenderPass) & m_scenePassCullMask, "RenderScene() called on pass which was not in m_scenePassCullMask");

        if (m_setViewPerSubPass)
            BeginView(device);

        m_view->RenderPass(device, *m_scene, sceneRenderPass);

        if (m_setViewPerSubPass)
            EndView(device);
    }

    bool HasSkyBox() const { return (m_sceneRendererFlags & SceneRendererFlags_HasSkyBox) != 0; }

    GraphBuilder2::ResourceHandle CreateDepthOutput(
        GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams, bool allowNull, const GraphBuilder2::Scale* outputScale = nullptr, uint numLayers = 1);
    GraphBuilder2::Scene m_renderGraphScene;
    View* m_view;
    Camera* m_camera;
    Scene* m_scene;
    ViewLighting m_viewLighting;
    DeviceRenderTargetFormat m_format;
    int m_downscale;
    int m_sceneRendererFlags;
    int m_sceneFlags;
    int m_scenePassCullMask;
    bool m_setViewPerSubPass;

private:
    const char* m_depthName;
};
