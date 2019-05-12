// see cbLighting in Lighting.hlsh (used by both forward and deferred rendering)
// frequency (eg. per object, per frame) you set this is up to caller
#pragma once
#include "stdafx.h"

struct Light;
class Camera;

// dx11 style rect: where right is confusingly a width if x is 0
struct ScissorRect
{
    int left, top, right, bottom;

    int GetWidth() const { return (right - left); }
    int GetHeight() const { return (bottom - top); }
};

struct DeviceLight
{
    void                Init(const Light& srcLight, Camera* camera, const ScissorRect& viewportRect, ScissorRect& scissorRect);

    DirectX::XMFLOAT3   m_lightPosDir;
    float               m_lightInvRadiusSquare;

    DirectX::XMFLOAT3   m_lightColour;
    float               m_padding;
};

static const unsigned int MaxLights = 4;
struct DeviceMultiLightData
{
    DirectX::XMFLOAT2   m_depthPlanes;
    DirectX::XMFLOAT2   m_specPowerRange;

    DirectX::XMFLOAT3   m_ambient;
    float               m_padding1;

    DeviceLight         m_lights[MaxLights];
};
