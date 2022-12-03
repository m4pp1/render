#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Pass.h"
#include "Renderer/Scene/Scene.h"
#include "Renderer/View/View.h"
#include "Renderer/View/ViewLighting.h" // reluctant dep, but means we can pass stack data
#include "RenderAPI/Core/Camera/ShadowParams.h"

class ViewLighting;
class Camera;
class Scene;
class SceneRendererPass;

constexpr int SceneRendererFlags_HasSkyBox    = 0x0001;
constexpr int SceneRendererFlags_RunInitables = 0x0002;
constexpr int SceneRendererFlags_SetViewPerSubPass = 0x0004;

// ideally this wouldn't be defined in this header, but this is some way of getting a block of data to the main pass and probably have some callbacks
// possibly this could even mostly just be a backpointer to ShadowSceneRendererRenderPass
struct ShadowPassConfig : ShadowCallback
{
    // persistant data
    const char* m_shadowMapName;
    class ShadowSceneRendererRenderPass* m_pass;

    // attach data (strictly: this is platform specific)
    ShadowAttachData m_attachData;

    // TODO: rename ApplyToSubPassSetup()
    void Apply(Pass::SubPassSetup& shadowReceiverSubPassSetup, PipelineStateVariant& variant);

    //
    const ShadowAttachData* GetAttachData() { return &m_attachData; }
    const ShadowData::CascadeData* GetCascadeData(int lightIndex) override;
    const ShadowParams::HLSL* GetGlobals() override;

    //
    void BeginMainPass(Device* device);
    void BeginSubPass(Device* device);
    void EndSubPass(Device* device);
    void EndMainPass(Device* device);
};

class SceneRendererPass : public Pass
{
public:
    SceneRendererPass(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, ShadowPassConfig* shadowPassConfig, const int sceneRendererFlags, const int sceneFlags)
        : Pass(sceneName)
        , m_shadowPassConfig(shadowPassConfig)
        , m_format(format)
        , m_downscale(downscale)
        , m_depthName(depthName)
        , m_sceneRendererFlags(sceneRendererFlags)
        , m_sceneFlags(sceneFlags)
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
    void Begin(Device* device)
    {
        if (m_shadowPassConfig) 
            m_shadowPassConfig->BeginMainPass(device);

        if (!m_setViewPerSubPass)
            BeginView(device);
    }

    void End(Device* device)
    {
        if (!m_setViewPerSubPass)
            EndView(device);

        if (m_shadowPassConfig)
            m_shadowPassConfig->EndMainPass(device);
    }

private:
    void BeginView(Device* device)
    {
        bool runInitables = (m_sceneRendererFlags & SceneRendererFlags_RunInitables) != 0;
        m_view->RenderBegin(device, *m_scene, m_camera, &m_viewLighting, m_sceneFlags, runInitables);
    }

    void EndView(Device* device)
    {
        m_view->RenderEnd(device, *m_scene);
    }

protected:
    void RenderScene(Device* device, SceneRenderPass sceneRenderPass)
    {
        if (m_setViewPerSubPass)
            BeginView(device);

        m_view->RenderPass(device, *m_scene, sceneRenderPass);

        if (m_setViewPerSubPass)
            EndView(device);
    }

    bool HasSkyBox() const { return (m_sceneRendererFlags & SceneRendererFlags_HasSkyBox) != 0; }

    ShadowPassConfig* m_shadowPassConfig;
    View* m_view;
    Camera* m_camera;
    Scene* m_scene;
    ViewLighting m_viewLighting;
    DeviceRenderTargetFormat m_format;
    int m_downscale;
    const char* m_depthName;
    int m_sceneRendererFlags;
    int m_sceneFlags;
    bool m_setViewPerSubPass;
};
