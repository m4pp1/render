#include "stdafx.h"
#include "Renderer/View/View.h"
#include "Renderer/View/ViewLighting.h"
#include "Renderer/Scene/Scene.h"
#include "RenderAPI/Core/Camera/Frustum.h"
#include "RenderAPI/Device.h"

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
    device->SetPerViewConstants();
    viewLighting.SetOnDevice(device);

    scene.Render(device);

	device->EndView();

    if (m_name)
        device->PopDebugEvent();
}
