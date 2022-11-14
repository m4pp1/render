#pragma once
#include "stdafx.h"
#include "RenderAPI/Core/Light/Light.h"

class Camera;
class Device;

class ViewLighting
{
public:
    ViewLighting();

    // local storage functions
    void SetGlobalLights(const glm::vec3& ambientLight, const Light* lights, const size_t numLights)
    {
        m_ambientLight = ambientLight;
        m_numGlobalLights = std::min(numLights, (size_t)MaxGlobalLights);
        memcpy(&m_globalLights, lights, sizeof(Light) * m_numGlobalLights);
    }

    void SetDeferredLights(const Light* lights, const size_t numLights)
    {
        m_numDeferredLights = std::min(numLights, (size_t)MaxDeferredLights);
        memcpy(&m_deferredLights, lights, sizeof(Light) * m_numDeferredLights);
    }

    // device functions
    void SetGlobalLightsOnDevice(Device* device, const bool setShadowMatrices) const;
    const Light* GetDeferredLights(size_t& numLights) { numLights = m_numDeferredLights; return m_deferredLights; }

    void DebugRender(Camera* camera, const bool isDeferredView) const;

private:
    void DebugRenderLight(const Light& light, Camera* camera) const;

    glm::vec3           m_ambientLight;

    static const int    MaxGlobalLights = 64;
    Light               m_globalLights[MaxGlobalLights];
    size_t              m_numGlobalLights;

    static const int    MaxDeferredLights = 64;
    Light               m_deferredLights[MaxDeferredLights];
    size_t              m_numDeferredLights;
};
