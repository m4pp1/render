#include "stdafx.h"
#include "View/View.h"
#include "View/ViewLighting.h"
#include "Scene.h"
#include "SceneRenderPass.h"
#include "Device.h"

void View::Render(Device* device, Camera* camera, Scene& scene, const ViewLighting& viewLighting, bool isClippingPass, DeferredLighting* deferredLighting, Texture* depthStencilTexture)
{
    if (m_name)
        device->PushDebugEvent(m_name);

    device->BeginFrame(isClippingPass, deferredLighting, depthStencilTexture);
    device->SetCamera(camera);
    device->SetPerFrameConstants();
    viewLighting.SetOnDevice(device);
    scene.Render(device, SceneRenderPass_Main); // Scene can't be const?
}

void View::PostRender(Device* device, Scene& scene, Texture* overrideRenderTarget, Texture* overrideDepthStencil)
{
    device->ApplyDeferredLighting(overrideRenderTarget, overrideDepthStencil);

    scene.Render(device, SceneRenderPass_Transparent);

    if (m_name)
        device->PopDebugEvent();
}
