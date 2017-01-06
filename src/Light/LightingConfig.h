#include "stdafx.h"
#pragma once

class LightingConfig
{
public:
    friend class Device;

    LightingConfig()
    {
        Reset();
    }

    void Reset()
    {
        m_numLights = 0;
        m_lightFlagsPoint = 0;
    }

    void AddDirLight()
    {
        m_numLights++;
    }

    void AddPointLight()
    {
        m_lightFlagsPoint |= (1 << m_numLights);
        m_numLights++;
    }

private:
    unsigned int 	m_lightFlagsPoint;
    unsigned int 	m_numLights;
};
