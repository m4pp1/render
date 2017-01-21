#include "stdafx.h"
#pragma once

struct Light
{
    Light()
        :   m_worldSpaceDirectional(false) 
    {
    }

    DirectX::XMFLOAT3   m_vector;        // position or view space direction
    float               m_radius;

    DirectX::XMFLOAT3   m_colour;
    bool                m_isPoint;       // else, is directional
    bool                m_worldSpaceDirectional;
};
