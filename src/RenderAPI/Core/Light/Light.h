#include "stdafx.h"
#pragma once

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
        m_name[0] = 0;
    }

    void                SetupLightCamera(const Camera* sceneCamera, Camera& lightCamera) const;

    glm::vec3           m_vector;        // position or view space direction (TODO: vec4?)
    float               m_radius;

    glm::vec3           m_colour;
    bool                m_isPoint;       // else, is directional
    bool                m_worldSpaceDirectional;
    unsigned char       m_debugRenderflags;

    void                SetName(const std::string& name) { strcpy(m_name, name.c_str()); }
    const char*         GetName() const { return m_name; }
    char                m_name[64];
};
