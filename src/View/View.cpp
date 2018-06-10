#include "stdafx.h"
#include "View/View.h"
#include "View/ViewLighting.h"
#include "Camera/Frustum.h"
#include "Scene/Scene.h"
#include "Scene/SceneRenderPass.h"
#include "Device.h"

void View::Render(Device* device, Camera* camera, Scene& scene, const ViewLighting& viewLighting)
{
    InternalRender(device, camera, scene, viewLighting, NULL);
}

void View::InternalRender(Device* device, Camera* camera, Scene& scene, const ViewLighting& viewLighting, Device::ViewVars* viewVars)
{
    if (m_name)
        device->PushDebugEvent(m_name);

    // setup
    device->BeginFrame(viewVars);
    device->SetCamera(camera);
    device->SetPerFrameConstants();
    viewLighting.SetOnDevice(device);

    // build culling object (ultimately could be octree etc)
    Frustum frustum(*camera);

    // main pass render
    scene.Render(device, &frustum, SceneRenderPass_Opaque); // Scene can't be const?

    // light to target
    device->ApplyDeferredLighting();

    // transparent render
    scene.Render(device, &frustum, SceneRenderPass_Transparent);

    if (m_name)
        device->PopDebugEvent();
}
