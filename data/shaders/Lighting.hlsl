#include "VulkanBindings.hlsl"
//--------------------------------------------------------------------------------------
// Globals
//--------------------------------------------------------------------------------------

//#define CHEAP_BLINN_PHONG
//#define GAMMA_CONVERSION_IN_SHADER // USE_SRGB is preferable << TODO: really we should pass a define from cpp to hlsl

struct LightData
{
    float3      m_vLightPosDir;
    float       m_fLightInvRadiusSquare;

    float3      m_vLightColour;
    float       m_fPadding2;
};

struct DeviceMultiLightData
{
    float2      g_vDepthPlanes;
    float2      g_specPowerRange;

    float3      g_vAmbient;
    float       g_fPadding1;

    LightData   g_lights[4];
};

// binding,set
// we'll put this in set 0, it should move to set 2 (ie. GlobalDescriptorSetBinding_Lighting, DescriptorSet_Global)
VK_BINDING(LightingDescriptorSetBinding_LightingUniforms, DescriptorSet_Lighting) cbuffer cbLighting : register(b3)
{
    DeviceMultiLightData    g_lighting;
}

struct PixelData
{
    float3 vPositionView;
    float3 vNormalView;
    float3 vDiffuseColour;
    float3 vSpecularColour;
    float  fSpecularPower;
};

float GetLinearDepth(float depthBufferValue)
{
    return g_lighting.g_vDepthPlanes.y / (depthBufferValue - g_lighting.g_vDepthPlanes.x); // reading from dx depth buffer
}

float PackSpecPower(float fSpecPower)
{
#ifdef DEFERRED_LIGHTING
    fSpecPower = (fSpecPower - g_lighting.g_specPowerRange.x) / g_lighting.g_specPowerRange.y;
#endif
    return fSpecPower;
}

float UnpackSpecPower(float fPackedSpecPower)
{
#ifdef DEFERRED_LIGHTING
    fPackedSpecPower = (fPackedSpecPower * g_lighting.g_specPowerRange.y) + g_lighting.g_specPowerRange;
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

float3 ApplyLightHelper(
    PixelData pix,
    float3 vLightDirView,
    float3 vLightColour)
{
    float3 vColour = pix.vDiffuseColour;

    #ifdef DIFFUSE_LIGHTING
    float fDiffuse = saturate(dot(vLightDirView, pix.vNormalView));
    vColour *= fDiffuse;
    #endif

    #if defined(SPECULAR_LIGHTING) && 1
    if (fDiffuse > 0) // needed? (yup, otherwise we specular light the backface - only really an issue for two-sided stuff)
    {
        // additional ref, per http://stackoverflow.com/questions/26639402/specular-reflection-in-hlsl

        float3 vertexToEye = normalize(-pix.vPositionView);

        #ifdef CHEAP_BLINN_PHONG // Blinn–Phong
        float3 L = vLightDirView; // nb. not negated. so presumably my light vector is wrong
        float3 halfVector = normalize(L + vertexToEye);
        float fSpecular = saturate(dot(pix.vNormalView, halfVector));
        #else // full Phong (reflect() is expensive)
        float3 lightReflect = normalize(reflect(-vLightDirView, pix.vNormalView));
        float fSpecular = saturate(dot(vertexToEye, lightReflect));
        #endif

        fSpecular = pow(fSpecular, pix.fSpecularPower);

        vColour += (pix.vSpecularColour * fSpecular);
    }
    #endif

    return vColour * vLightColour;
}

float3 ApplyDirLight(
    PixelData pix,
    LightData light)
{
    return ApplyLightHelper(pix, light.m_vLightPosDir, light.m_vLightColour);
}

float3 ApplyPosLight(
    PixelData pix,
    LightData light)
{
    // convert from relative position to directional
    float3 vLightDirView = light.m_vLightPosDir - pix.vPositionView;
    // calculate falloff (remember: falloff is inverse-square law, not linear)
    // get distanceSquare, divide by radiusSquare (actually we can just multiply distanceSquare by 1/radiusSquare)
    float fDistViewSquare = dot(vLightDirView, vLightDirView);
    float fDistLinear = fDistViewSquare * light.m_fLightInvRadiusSquare;
    // clamp at 1 
    fDistLinear = min(fDistLinear, 1.0f);
    // then lighting is 1 - value (ie. 1 = far, 0 = near)
    float fFalloffMultiplier = 1.0f - fDistLinear;

    // then diffuse light against it
    // specular lighting should also work as-is, as the light is now in view space
    float3 colour = ApplyLightHelper(pix, normalize(vLightDirView), light.m_vLightColour);

    return colour * fFalloffMultiplier;
}

float3 GammaToLinear(float3 colour)
{
#ifdef GAMMA_CONVERSION_IN_SHADER
    return pow(colour, 2.2f);
#else
    return colour;
#endif
}

float3 LinearToGamma(float3 colour)
{
#ifdef GAMMA_CONVERSION_IN_SHADER
    return pow(colour, 1.0f / 2.2f);
#else
    return colour;
#endif
}

// - this is a bit weird: allow lightData to come from somewhere other than cbLighting
//   but everything else will still come from cbLighting
// - it would be a bit clearer if the cbuffer was split into 'per frame' and 'lighting data' 
//   and the 'per frame' helper functions probably moved to another file
float3 ApplyLighting(
    DeviceMultiLightData lightData,
    float3 vPositionView,
    float3 vNormalView,
    float3 vDiffuseColour,
    float3 vSpecularColour,
    float  fSpecularPower )
{
    // pack data up into a struct so the code looks cleaner
    // in practice the optimiser is insanely good at removing all this)
    PixelData pix;
    pix.vPositionView = vPositionView;
    pix.vNormalView = vNormalView;
    pix.vDiffuseColour = GammaToLinear(vDiffuseColour);
    pix.vSpecularColour = vSpecularColour;
    pix.fSpecularPower = fSpecularPower;

    float3 colour = float3(0, 0, 0);
    
    #if defined(AMBIENT_LIGHTING)
    colour += pix.vDiffuseColour * lightData.g_vAmbient;
    #endif

    #if   defined(APPLY_LIGHT_DIR_0)
    colour += ApplyDirLight(pix, lightData.g_lights[0]);
    #elif defined(APPLY_LIGHT_POS_0)
    colour += ApplyPosLight(pix, lightData.g_lights[0]);
    #endif

    #if   defined(APPLY_LIGHT_DIR_1)
    colour += ApplyDirLight(pix, lightData.g_lights[1]);
    #elif defined(APPLY_LIGHT_POS_1)
    colour += ApplyPosLight(pix, lightData.g_lights[1]);
    #endif

    return LinearToGamma(colour);
}