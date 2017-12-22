#include "stdafx.h"
#include "View/View.h"
#include "View/ViewLighting.h"
#include "Scene.h"
#include "Device.h"

void View::Render(Device* device, Camera* camera, Scene& scene, const ViewLighting& viewLighting, DeferredLighting* deferredLighting, Texture* depthStencilTexture)
{
    if (m_name)
        device->PushDebugEvent(m_name);

    device->BeginFrame(deferredLighting, depthStencilTexture);
    device->SetCamera(camera);
    device->SetPerFrameConstants();
    viewLighting.SetOnDevice(device);
    scene.Render(device); // Scene can't be const?
}

void View::PostRender(Device* device, Texture* overrideRenderTarget, Texture* overrideDepthStencil)
{
    device->ApplyDeferredLighting(overrideRenderTarget, overrideDepthStencil);

    if (m_name)
        device->PopDebugEvent();
}
