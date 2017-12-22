#include "stdafx.h"
#include "View/View.h"
#include "View/ViewLighting.h"
#include "Scene.h"
#include "SceneRenderPass.h"
#include "Device.h"

void View::Render(Device* device, Camera* camera, Scene& scene, const ViewLighting& viewLighting)
{
    InternalRender(device, camera, scene, viewLighting, false);
}

void View::InternalRender(Device* device, Camera* camera, Scene& scene, const ViewLighting& viewLighting, bool isClippingPass, DeferredLighting* deferredLighting, Texture* overrideRenderTarget, Texture* overrideDepthStencil)
{
    if (m_name)
        device->PushDebugEvent(m_name);

    // setup
    device->BeginFrame(isClippingPass, deferredLighting, overrideDepthStencil);
    device->SetCamera(camera);
    device->SetPerFrameConstants();
    viewLighting.SetOnDevice(device);

    // main pass render
    scene.Render(device, SceneRenderPass_Main); // Scene can't be const?

    // light to target
    device->ApplyDeferredLighting(overrideRenderTarget, overrideDepthStencil);

    // transparent render
    scene.Render(device, SceneRenderPass_Transparent);

    if (m_name)
        device->PopDebugEvent();
}
