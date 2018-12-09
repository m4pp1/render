// types previously in Device.h
// moved out to reduce dependencies on Device.h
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

enum DeviceRenderTargetFormat
{
    DeviceRenderTargetFormat_BackBufferCompatible,
    DeviceRenderTargetFormat_ARGB_Float,
    DeviceRenderTargetFormat_ARGB_U8,
    DeviceRenderTargetFormat_ARGB_U8_Linear,
    DeviceRenderTargetFormat_R_Float,
    DeviceRenderTargetFormat_R_U8_Linear,

    num_DeviceRenderTargetFormat,

    // these could be redefined to _U8 versions if you don't want bloom etc. postprocessing
    DeviceRenderTargetFormat_DefaultColourTarget = DeviceRenderTargetFormat_ARGB_Float,
    DeviceRenderTargetFormat_DefaultMonoTarget = DeviceRenderTargetFormat_R_Float,
};

enum DeviceTopology
{
    DeviceTopology_Points,
    DeviceTopology_TriList,
    DeviceTopology_TriStrip,
    DeviceTopology_LineList,

    num_DeviceTopology
};
