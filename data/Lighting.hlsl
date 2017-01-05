//#define CHEAP_BLINN_PHONG

cbuffer cbLighting : register(b3)
{
    float       g_fAmbient      : packoffset(c0.x);
    float3      g_vLightDir     : packoffset(c0.y);
    float3      g_vLightColour  : packoffset(c1);

    /*
    float3      g_vSpotColour   : packoffset(c1);
    float       g_fPadding      : packoffset(c1.w)

    float3      g_vSpotPosition : packoffset(c2);
    float       g_fSpotRadius   : packoffset(c2.w);
    */
};

float3 ApplyAmbientLighting(
    float3 vDiffuseColour,
    float  fAmbient)
{
    return vDiffuseColour * fAmbient;
}

float3 ApplyDirLighting(
    float3 vPositionView,
    float3 vNormalView,
    float3 vDiffuseColour,
    float3 vSpecularColour,
    float  fSpecularPower,
    float3 vLightDirView)
{
    float3 vColour = vDiffuseColour;

    #ifdef DIFFUSE_LIGHTING
    float fDiffuse = saturate(dot(vLightDirView, vNormalView));
    vColour *= fDiffuse;
    #endif

    #if defined(SPECULAR_LIGHTING) && 1
    //if (fDiffuse > 0) // needed? (yup, otherwise we specular light the backface)
    {
        // additional ref, per http://stackoverflow.com/questions/26639402/specular-reflection-in-hlsl

        float3 vertexToEye = normalize(-vPositionView);

        #ifdef CHEAP_BLINN_PHONG // Blinn–Phong
        float3 L = vLightDirView; // nb. not negated. so presumably my light vector is wrong
        float3 halfVector = normalize(L + vertexToEye);
        float fSpecular = saturate(dot(vNormalView, halfVector));
        #else // full Phong (reflect() is expensive)
        float3 lightReflect = normalize(reflect(-vLightDirView, vNormalView));
        float fSpecular = saturate(dot(vertexToEye, lightReflect));
        #endif

        fSpecular = pow(fSpecular, fSpecularPower);

        vColour += (vSpecularColour * fSpecular);
    }
    #endif

    return vColour;
}