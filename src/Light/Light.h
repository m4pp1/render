#include "stdafx.h"
#pragma once

#ifdef _DEBUG
    #define LIGHT_RENDER_MARKERS
    #define LIGHT_STORE_NAME
#endif

class Camera;

struct Light
{
    Light()
        :   m_worldSpaceDirectional(false) 
    {
        #ifdef LIGHT_STORE_NAME
        m_name[0] = 0;
        #endif
    }

    DirectX::XMFLOAT3   m_vector;        // position or view space direction
    float               m_radius;

    DirectX::XMFLOAT3   m_colour;
    bool                m_isPoint;       // else, is directional
    bool                m_worldSpaceDirectional;

    #ifdef LIGHT_STORE_NAME
    void                SetName(const std::string& name) { strcpy_s(m_name, name.c_str()); }
    const char*         GetName() const { return m_name; }

    char                m_name[64];
    #else
    void                SetName(const std::string& name) {}
    #endif

    DirectX::XMMATRIX   GetWorldMatrix(Camera* camera) const;
};
