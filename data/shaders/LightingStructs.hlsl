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
    matrix      m_frozenViewMatrix;

    float       m_shadowBias;
    float       m_shadowStrength;
    float       m_cascadeDepthBias, m_padding1;

    float4      m_cascadeDistances; // avoid array use to workaround hlsl packing array elements to 16 bytes
    float4      m_fixedCascadeDistances;

    float3      m_viewSpaceHitPos;
    float       m_padding2;
};

struct DeviceMultiLightData
{
    float3      g_vAmbient;
    int         g_debugInt;

    LightData   g_lights[4];

    ShadowGlobals   g_shadowGlobals;
};

#endif