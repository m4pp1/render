#include "stdafx.h"
#include "Renderer/View/View.h"
#include "Renderer/View/ViewLighting.h"
#include "Renderer/Scene/Scene.h"
#include "RenderAPI/Device.h"

void View::RenderBegin(Device* device, Scene& scene, Camera* camera, const ViewLighting* viewLighting, const bool isDeferredView)
{
    device->BeginView(&m_viewVars);
    device->SetCamera(camera);
    device->SetPerViewConstants();
    viewLighting->SetGlobalLightsOnDevice(device);
    viewLighting->DebugRender(camera, isDeferredView);

    scene.RenderBegin(device);
}

void View::RenderPass(Device* device, Scene& scene, SceneRenderPass sceneRenderPass)
{
    scene.RenderPass(device, sceneRenderPass);
}

void View::RenderEnd(Device* device, Scene& scene)
{
    scene.RenderEnd(device);

    device->EndView();
}
