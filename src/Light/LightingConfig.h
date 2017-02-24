#include "stdafx.h"
#pragma once

class ConstantBuffer;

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
        m_customConstantBuffer = NULL;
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

    const unsigned int GetNumPointLights() const
    {
        unsigned int numLights = 0;
        for (unsigned int mask = 1U; mask < (1U << m_numLights); mask <<= 1U)
            if (m_lightFlagsPoint & mask)
                ++numLights;
        return numLights;
    }

    const unsigned int GetNumDirLights() const
    {
        unsigned int numLights = 0;
        for (unsigned int mask = 1U; mask < (1U << m_numLights); mask <<= 1U)
            if ((m_lightFlagsPoint & mask)==0)
                ++numLights;
        return numLights;
    }

    // if specified, SetGlobalLights will write lights to the specified constant buffer instead
    void SetCustomConstantBuffer(ConstantBuffer* constantBuffer)
    {
        m_customConstantBuffer = constantBuffer;
    }

private:
    ConstantBuffer* m_customConstantBuffer;
    unsigned int 	m_lightFlagsPoint;
    unsigned int 	m_numLights;
};
