#include "stdafx.h"
#include "Tweak/TweakClass.h"
#include "Renderer/View/ViewLighting.h"

// don't rely on the ifdefs in this file because it's included before most of them are defined >_<
class DefaultGlobalLights : public TweakClass
{
public:
    DefaultGlobalLights(float& ambient)
        : m_ambient(ambient)
    {
#ifdef GLOBAL_POS_LIGHT
        m_global.m_vector = glm::vec3(0, 0, -1.0f); m_global.m_radius = 10.0f;
        //DirectX::XMStoreFloat3(&light.m_vector, camera.GetEyePos()); m_global.m_radius = 150.0f;
        m_global.m_isPoint = true;
#else
        m_global.m_vector = glm::vec3(0, 0.0f, 1);
        //m_global.m_vector = DirectX::XMFLOAT3(0.5f, 1.0f, -0.5f);
        m_global.m_isPoint = false;
        //m_global.m_worldSpaceDirectional = true;
#endif

#ifdef SKINANDBONES_REF_TEST
        m_global.m_vector = DirectX::XMFLOAT3(-1000.0f, 200.0f, 0);
        m_global.m_worldSpaceDirectional = true;
#endif

#ifdef TERRAIN_TEST
        m_global.m_vector = glm::vec3(0.42f, 0.39f, 0.23f);
        m_global.m_worldSpaceDirectional = true;
#endif

        m_global.m_colour = glm::vec3(1.0f, 1.0f, 1.0f);
    }

    void AddTweakables()
    {
        RegisterRangedFloat("GlobalLight.Ambient", m_ambient, 0, 1);
        RegisterRangedFloat3("GlobalLight.Colour", m_global.m_colour, TweakClass::AxisType_RGB, 0, 1);
        RegisterRangedFloat3("GlobalLight.Vector", m_global.m_vector, TweakClass::AxisType_XYZ, -1, 1);
#ifdef GLOBAL_POS_LIGHT
        // i assume all point lights are in worldspace, so just hide this
#else
        RegisterBool("GlobalLight.WorldSpace", m_global.m_worldSpaceDirectional);
#endif
    }

    void SetOnViewLighting(ViewLighting& viewLighting)
    {
        glm::vec3 ambientLight(m_ambient);

#ifdef GLOBAL_POS_LIGHT
#else
        if (m_globalShowName)
            m_global.SetName(m_global.m_isPoint ? "WorldPosLight" : (m_global.m_worldSpaceDirectional ? "WorldDirLight" : "ViewDirLight"));
#endif

        viewLighting.SetGlobalLights(ambientLight, &m_global, 1);
    }

    void SetGlobalLightVector(const glm::vec3& lightVector) { m_global.m_vector = lightVector; }
    void SetGlobalLightWorldSpace(bool worldSapce) { m_global.m_worldSpaceDirectional = true; }
    void HideDebugName() { m_globalShowName = false; }

    const Light& GetGlobalLight() const { return m_global; } // beware this may or may not be in view space >_< (see m_worldSpaceDirectional)

private:
    Light m_global;
    bool m_globalShowName = true;
    float& m_ambient;
};
