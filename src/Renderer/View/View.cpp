#include "stdafx.h"
#include "Renderer/View/View.h"
#include "Renderer/View/ViewLighting.h"
#include "Renderer/Scene/Scene.h"
#include "Renderer/Scene/SceneFlags.h"
#include "RenderAPI/Device.h"

void View::RenderBegin(Device* device, Scene& scene, Camera* camera, const ViewLighting* viewLighting, const int extraSceneFlags)
{
    const int sceneFlags = m_sceneFlags | extraSceneFlags;

    camera = OverrideCamera(camera);

    // TODO: both ShadowSceneRendererPass and i think reflection passes are going to end up calling BeginView()
    //       which sets up all Initables (which include DebugPass), probably we want something in sceneFlags to prevent that from happening
    device->BeginView();
    device->SetCamera(camera, m_cameraOffset);
    viewLighting->SetGlobalLightsOnDevice(device);
    viewLighting->DebugRender(camera, (sceneFlags & SceneFlags_IsDeferredPass) != 0);

    scene.RenderBegin(device, sceneFlags);
}

void View::RenderPass(Device* device, Scene& scene, const SceneRenderPass sceneRenderPass)
{
    scene.RenderPass(device, sceneRenderPass);
}

void View::RenderEnd(Device* device, Scene& scene)
{
    scene.RenderEnd(device);

    device->EndView();
}
