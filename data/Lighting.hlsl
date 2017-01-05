//--------------------------------------------------------------------------------------
// Globals
//--------------------------------------------------------------------------------------

//#define CHEAP_BLINN_PHONG

struct LightData
{
    float3      g_vLightPosDir;
    float       g_fLightRadius;

    float3      g_vLightColour;
    float       g_fPadding;
};

cbuffer cbLighting : register(b3)
{
    float3      g_vAmbient;
    float       g_fPadding1;

    LightData   g_lights[4];
};

struct PixelData
{
    float3 vPositionView;
    float3 vNormalView;
    float3 vDiffuseColour;
    float3 vSpecularColour;
    float  fSpecularPower;
};

float3 ApplyDirLighting(
    PixelData pix,
    LightData light)
{
    float3 vLightDirView = light.g_vLightPosDir;
    float3 vColour = pix.vDiffuseColour;

    #ifdef DIFFUSE_LIGHTING
    float fDiffuse = saturate(dot(vLightDirView, pix.vNormalView));
    vColour *= fDiffuse;
    #endif

    #if defined(SPECULAR_LIGHTING) && 1
    //if (fDiffuse > 0) // needed? (yup, otherwise we specular light the backface)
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

    return vColour * light.g_vLightColour;
}

float3 ApplyLighting(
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
    pix.vDiffuseColour = vDiffuseColour;
    pix.vSpecularColour = vSpecularColour;
    pix.fSpecularPower = fSpecularPower;

    float3 colour = vDiffuseColour.rgb * g_vAmbient;

    #ifdef APPLY_LIGHT_DIR_0
    colour += ApplyDirLighting(pix, g_lights[0]);
    #endif

    #ifdef APPLY_LIGHT_DIR_1
    colour += ApplyDirLighting(pix, g_lights[0]);
    #endif

    return colour;
}