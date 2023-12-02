#include "VulkanBindings.hlsl"
#include "LightingStructs.hlsl"
#include "Shadows.hlsl"
//--------------------------------------------------------------------------------------
// Globals
//--------------------------------------------------------------------------------------

//#define CHEAP_BLINN_PHONG
//#define GAMMA_CONVERSION_IN_SHADER // USE_SRGB is preferable << TODO: really we should pass a define from cpp to hlsl

#ifdef VULKAN_USE_SINGLE_LIGHT_PUSH_CONSTANTS
// avoid cbLighting, it'll confuse things
#else
// binding,set
// we'll put this in set 0, it should move to set 2 (ie. GlobalDescriptorSetBinding_Lighting, DescriptorSet_Global)
VK_BINDING(LightingDescriptorSetBinding_LightingUniforms, DescriptorSet_ViewLighting) cbuffer cbLighting : register(b3)
{
    DeviceMultiLightData    g_lighting;
}
#endif

struct PixelData
{
    float3 vPositionView;
    float3 vNormalView;
    float3 vDiffuseColour;
    float3 vSpecularColour;
    float  fSpecularPower;
};

float3 ApplyLightHelper(
    PixelData pix,
    float3 vViewToLight, // see comment in ApplyDirLight()
    float3 vLightColour)
{
    float3 vColour = pix.vDiffuseColour;

    #ifdef DIFFUSE_LIGHTING
    float fDiffuse = saturate(dot(vViewToLight, pix.vNormalView));
    vColour *= fDiffuse;
    #endif

    #if defined(SPECULAR_LIGHTING) && 1
    if (fDiffuse > 0) // needed? (yup, otherwise we specular light the backface - only really an issue for two-sided stuff)
    {
        // additional ref, per http://stackoverflow.com/questions/26639402/specular-reflection-in-hlsl
        float3 vertexToEye = normalize(-pix.vPositionView);

        #ifdef CHEAP_BLINN_PHONG // Blinn–Phong
        float3 L = vViewToLight;
        float3 halfVector = normalize(L + vertexToEye);
        float fSpecular = saturate(dot(pix.vNormalView, halfVector));
        #else // full Phong (reflect() is expensive)
        float3 lightReflect = normalize(reflect(-vViewToLight, pix.vNormalView));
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
    // prior to this i'd been using vLightDirView directly, and my lights had been "vector to light" rather than "light direction vector"
    // even though this is less hassle, it's quite confusing to debug
    // convert from a 'viewspace direction vector' to a 
    return ApplyLightHelper(pix, -light.m_vLightPosDir, light.m_vLightColour);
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
    float  fSpecularPower)
{
    // pack data up into a struct so the code looks cleaner
    // in practice the optimiser is insanely good at removing all this)
    PixelData pix;
    pix.vPositionView = vPositionView;
    pix.vNormalView = vNormalView;
    pix.vDiffuseColour = GammaToLinear(vDiffuseColour);
    pix.vSpecularColour = vSpecularColour;
    pix.fSpecularPower = fSpecularPower;

    float3 ambient = float3(0, 0, 0);
    float3 colour = float3(0, 0, 0);
    
    #if defined(AMBIENT_LIGHTING)
    ambient = pix.vDiffuseColour * lightData.g_vAmbient;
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

    #ifdef USE_SHADOWS
    float2 shadowUV;
    float4 positionLight;
    float4 blends;
    float shadow = CalculateShadow(lightData, vPositionView, shadowUV, blends, positionLight);
    colour *= (1.0f - shadow);

    // worried about this, but doesn't seem to cause problems
    //if (blends[0] + blends[1] + blends[2] + blends[3] < 1.0f)
    //    colour.rgb = float3(1, 0, 0);
    //if (blends[0] + blends[1] + blends[2] + blends[3] > 1.0f)
    //    colour.rgb = float3(0, 0, 1);

    //colour.rgb = shadow;

    // debugs:
    //colour.r = shadow;
    //colour.rg = shadowUV; colour.b = shadow;
    #endif

    colour += ambient;

#if defined(USE_SHADOWS) && 1 // prefer forward rendering. deferred uses a multiply blend (possibly this should be optional)
    if (lightData.g_debugInt)
    {
        #if 0 // colourise shadows in bands
        if (shadow != 0.0f)
        {
            if (blends.x != 0)
                colour.r = 1.0f;
            else if (blends.y)
                colour.g = 1.0f;
            else if (blends.z)
                colour.b = 1.0f;
        }
        #elif 1
        if (shadow != 0.0f)
            colour.rgb = blends.xyz;
        #else // always just show bands
        colour.r = blends.x;
        colour.g = blends.y;
        colour.b = blends.z;
        //colour.a = blends.w;
        
        //colour.rgb = blends.x + blends.y + blends.z + blends.w;
        #endif

        //vPositionView = mul(vPositionView, lightData.g_shadowGlobals.m_lightMatrix);
        //colour.rgb = vPositionView.z;

        //if (vPositionView.z < lightData.g_shadowGlobals.m_cascadeDistances.x)
        //    colour.r = 1.0f;

        //colour.rgb = length(positionLight);

        #ifdef DEBUG_RETURN_VIEWSPACE_DEPTH
        // undo previous result and just write shadow value
        colour /= (1.0f - shadow);
        colour.r = shadow;
        #endif
    }
#endif

    return LinearToGamma(colour);
}