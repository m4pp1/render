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

#ifdef DEFERRED_LIGHTING_SLIM_GBUFFER
// method 4 from https://aras-p.info/texts/CompactNormalStorage.html
// cryengine 3 version, also here https://www.slideshare.net/guest11b095/a-bit-more-deferred-cry-engine3
float2 cry_encode(half3 n)
{
    half2 enc = normalize(n.xy) * (sqrt(-n.z*0.5 + 0.5));
    enc = enc * 0.5 + 0.5;
    return enc;
}
float3 cry_decode(half4 enc)
{
    half4 nn = enc * half4(2, 2, 0, 0) + half4(-1, -1, 1, -1);
    half l = dot(nn.xyz, -nn.xyw);
    nn.z = l;
    nn.xy *= sqrt(l);
    return nn.xyz * 2 + half3(0, 0, -1);
}
typedef float2 TNormal;
#else
typedef float4 TNormal;
#endif

TNormal PackNormal(float3 vNormal)
{
#if defined(DEFERRED_LIGHTING) && defined(DEFERRED_LIGHTING_SLIM_GBUFFER)
    return cry_encode(vNormal);
#endif
#if defined(DEFERRED_LIGHTING) && !defined(DEFERRED_LIGHTING_FLOAT_NORMALS)
    vNormal = (vNormal * 0.5f) + 0.5f;
#endif
    return float4(vNormal, 1.0f);
}

float3 UnpackNormal(float3 vNormal)
{
#if defined(DEFERRED_LIGHTING) && defined(DEFERRED_LIGHTING_SLIM_GBUFFER)
    return cry_decode(float4(vNormal.xy, 0, 0));
#endif
#if defined(DEFERRED_LIGHTING) && !defined(DEFERRED_LIGHTING_FLOAT_NORMALS)
    vNormal = (vNormal * 2.0f) - 1.0f;
#endif
    return vNormal.xyz;
}

// common output structure
struct PS_OUTPUT
{
#ifdef DEFERRED_LIGHTING
    float4 diffuseColour    : SV_TARGET0;
    float4 specularColour   : SV_TARGET1;
    TNormal normal          : SV_TARGET2;

    #ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
        float4 position     : SV_TARGET3;

        #ifdef VELOCITY
        float2 velocity     : SV_TARGET4;
        #endif
    #else
        #ifdef VELOCITY
        float2 velocity     : SV_TARGET3;
        #endif
    #endif

#else
    float4 finalColour      : SV_TARGET0;

    #ifdef VELOCITY
    float2 velocity         : SV_TARGET1;
    #endif
#endif
};
