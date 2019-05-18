// currently this is: the default set of lights for the scene.
// SetOnDevice() will call the two core lighting functions.
// but Scene can gather lights during it's update, if any exist, those will override these.
#pragma once
#include "stdafx.h"
#include "RenderAPI/Core/Light/Light.h"

class Device;

class ViewLighting
{
public:
    ViewLighting();

    void SetGlobalLights(const DirectX::XMFLOAT3& ambientLight, const Light* lights, int numLights)
    {
        m_ambientLight = ambientLight;
        m_numGlobalLights = std::min(numLights, MaxGlobalLights);
        memcpy(&m_globalLights, lights, sizeof(Light) * m_numGlobalLights);
    }

    void SetDeferredLights(const Light* lights, int numLights)
    {
        m_numDeferredLights = std::min(numLights, MaxDeferredLights);
        memcpy(&m_deferredLights, lights, sizeof(Light) * m_numDeferredLights);
    }

    void SetOnDevice(Device* device) const;

private:
    DirectX::XMFLOAT3   m_ambientLight;

    static const int    MaxGlobalLights = 64;
    Light               m_globalLights[MaxGlobalLights];
    int                 m_numGlobalLights;

    static const int    MaxDeferredLights = 64;
    Light               m_deferredLights[MaxDeferredLights];
    int                 m_numDeferredLights;
};
