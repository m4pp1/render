#ifndef __LIGHTING_STRUCTS_INCLUDED__
#define __LIGHTING_STRUCTS_INCLUDED__

#define NumCascades 4

struct LightData
{
    float3      m_vLightPosDir;
    float       m_fLightInvRadiusSquare;

    float3      m_vLightColour;
    float       m_fPadding2;

    matrix      m_shadowMatrix[NumCascades]; // array size must match ShadowParams::CPP::NumCascades
};

struct ShadowGlobals
{
    float       m_shadowBias;
    float       m_shadowStrength;
    float       m_padding1, m_padding2;

    float4      m_cascadeDistances; // avoid array use to workaround hlsl packing array elements to 16 bytes
};

struct DeviceMultiLightData
{
    float3      g_vAmbient;
    float       g_fPadding1;

    LightData   g_lights[4];

    ShadowGlobals   g_shadowGlobals;
};

#endif