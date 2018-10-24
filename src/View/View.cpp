#include "stdafx.h"
#include "View/View.h"
#include "View/ViewLighting.h"
#include "Camera/Frustum.h"
#include "Scene/Scene.h"
#include "Device.h"

void View::Render(Device* device, Camera* camera, Scene& scene, const ViewLighting& viewLighting)
{
    InternalRender(device, camera, scene, viewLighting, NULL);
}

void View::InternalRender(Device* device, Camera* camera, Scene& scene, const ViewLighting& viewLighting, Device::ViewVars* viewVars)
{
    if (m_name)
        device->PushDebugEvent(m_name);

    device->BeginView(viewVars);
    device->SetCamera(camera);
    device->SetPerFrameConstants();
    viewLighting.SetOnDevice(device);

    scene.Render(device);

	device->EndView();

    if (m_name)
        device->PopDebugEvent();
}
