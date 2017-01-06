#include "stdafx.h"
#pragma once

struct Light
{
    DirectX::XMFLOAT3   m_vector;        // position or view space direction
    float               m_radius;

    DirectX::XMFLOAT3   m_colour;
    bool                m_isPoint;       // else, is directional
};
