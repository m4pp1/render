#include "stdafx.h"
#include "Renderer/View/View.h"
#include "Renderer/View/ViewLighting.h"
#include "Renderer/Scene/Scene.h"
#include "Renderer/Scene/SceneFlags.h"
#include "RenderAPI/Device.h"

void View::RenderBegin(Device* device, Scene& scene, Camera* camera, const ViewLighting* viewLighting, const int extraSceneFlags, const bool runInitables, const int sceneRenderPassCullMask)
{
    const int sceneFlags = m_sceneFlags | extraSceneFlags;

    camera = OverrideCamera(camera);

    device->BeginView(runInitables);
    device->SetCamera(camera, m_cameraOffset, runInitables);
    viewLighting->SetGlobalLightsOnDevice(device);
    if (runInitables) // if !runInitables we won't call DebugText::SetViewMatrix() meaning DebugText::Queue3D() won't have inited g_inverseViewMatrix etc
        viewLighting->DebugRender(camera, (sceneFlags & SceneFlags_IsDeferredPass) != 0);

    scene.RenderBegin(device, sceneFlags, sceneRenderPassCullMask);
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
