#pragma once
#include "stdafx.h"

// see cbLighting in Lighting.hlsh (used by both forward and deferred rendering)
// frequency (eg. per object, per frame) you set this is up to caller
struct LightData
{
    DirectX::XMFLOAT3   m_lightPosDir;
    float               m_lightInvRadiusSquare;

    DirectX::XMFLOAT3   m_lightColour;
    float               m_padding;
};

static const unsigned int MaxLights = 4;
struct MultiLightData
{
    DirectX::XMFLOAT2   m_depthPlanes;
    DirectX::XMFLOAT2   m_specPowerRange;

    DirectX::XMFLOAT3   m_ambient;
    float               m_padding1;

    LightData           m_lights[MaxLights];
};
