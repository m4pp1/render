#include "stdafx.h"
#include "Renderer/View/ViewLighting.h"
#include "RenderAPI/Device.h"

ViewLighting::ViewLighting()
    : m_numGlobalLights(0)
    , m_numDeferredLights(0)
{
    // TODO: really we should have a default ambient light
}

void ViewLighting::SetOnDevice(Device* device) const
{
    device->SetGlobalLights(m_ambientLight, &m_globalLights[0], m_numGlobalLights);
    device->SetDeferredLights(m_deferredLights, m_numDeferredLights);
}