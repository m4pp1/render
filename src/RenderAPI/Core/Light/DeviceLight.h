// see cbLighting in Lighting.hlsh (used by both forward and deferred rendering)
// frequency (eg. per object, per frame) you set this is up to caller
#pragma once
#include "stdafx.h"
#include "RenderAPI/Core/Camera/ShadowParams.h"
#include "RenderAPI/DeviceTypes.h"

struct Light;
class Camera;

struct DeviceLight
{
    void                Init(const Light& srcLight, Camera* camera, const ScissorRect& viewportRect, ScissorRect& scissorRect);

    glm::vec3           m_lightPosDir;
    float               m_lightInvRadiusSquare;

    glm::vec3           m_lightColour;
    float               m_padding;

    // not all lights will need this, but it's simpler to store it here
    glm::mat4x4         m_shadowMatrix[ShadowParams::CPP::NumCascades];
};

static const unsigned int MaxLights = 4;
struct DeviceMultiLightData
{
    glm::vec3           m_ambient;
    float               m_padding1;

    DeviceLight         m_lights[MaxLights];
    ShadowParams::HLSL  m_shadowGlobals;
};
