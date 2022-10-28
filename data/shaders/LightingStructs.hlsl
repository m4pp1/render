#ifndef __LIGHTING_STRUCTS_INCLUDED__
#define __LIGHTING_STRUCTS_INCLUDED__

struct LightData
{
    float3      m_vLightPosDir;
    float       m_fLightInvRadiusSquare;

    float3      m_vLightColour;
    float       m_fPadding2;

    matrix      m_shadowMatrix[4]; // array size must match ShadowParams::CPP::NumCascades
};

struct ShadowGlobals
{
    float       m_shadowBias;
    float       m_shadowStrength;
};

struct DeviceMultiLightData
{
    float3      g_vAmbient;
    float       g_fPadding1;

    LightData   g_lights[4];

    ShadowGlobals   g_shadowGlobals;
};

#endif