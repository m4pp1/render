#include "stdafx.h"
#pragma once

#include "RenderAPI/Core/DebugUtil/Options/LightOptions.h"

class Camera;

struct Light
{
    const static unsigned char DebugRenderFlags_Locator =   0x01;
    const static unsigned char DebugRenderFlags_Name =      0x02;
    const static unsigned char DebugRenderFlags_Radius =    0x04;
    const static unsigned char DebugRenderFlags_All =       DebugRenderFlags_Locator | DebugRenderFlags_Name | DebugRenderFlags_Radius;

    Light()
        : m_worldSpaceDirectional(false) 
        , m_debugRenderflags(DebugRenderFlags_All)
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
    unsigned char       m_debugRenderflags;

    #ifdef LIGHT_STORE_NAME
    void                SetName(const std::string& name) { strcpy_s(m_name, name.c_str()); }
    const char*         GetName() const { return m_name; }

    char                m_name[64];
    #else
    void                SetName(const std::string& name) {}
    #endif

};

