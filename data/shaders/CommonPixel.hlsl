#include "CommonMatrix.hlsl"

// helper for linearise
float GetLinearDepth(float depthBufferValue)
{
    return g_vDepthPlanes.y / (depthBufferValue - g_vDepthPlanes.x); // reading from dx depth buffer
}

// specific pack/unpack functions for deferred rendering
float PackSpecPower(float fSpecPower)
{
#ifdef DEFERRED_LIGHTING
    fSpecPower = (fSpecPower - g_specPowerRange.x) / g_specPowerRange.y;
#endif
    return fSpecPower;
}

float UnpackSpecPower(float fPackedSpecPower)
{
#ifdef DEFERRED_LIGHTING
    fPackedSpecPower = (fPackedSpecPower * g_specPowerRange.y) + g_specPowerRange;
#endif
    return fPackedSpecPower;
}

float4 PackNormal(float3 vNormal)
{
#if defined(DEFERRED_LIGHTING) && !defined(DEFERRED_LIGHTING_FLOAT_NORMALS)
    vNormal = (vNormal * 0.5f) + 0.5f;
#endif
    return float4(vNormal, 1.0f);
}

float3 UnpackNormal(float3 vNormal)
{
#if defined(DEFERRED_LIGHTING) && !defined(DEFERRED_LIGHTING_FLOAT_NORMALS)
    vNormal = (vNormal * 2.0f) - 1.0f;
#endif
    return vNormal.xyz;
}
