//#define CHEAP_BLINN_PHONG

float3 ApplyLighting(
    float3 vPositionView,
    float3 vNormalView,
    float3 vDiffuseColour,
    float3 vSpecularColour,
    float  fSpecularPower,
    float3 vLightDirView,
    float  fAmbient)
{
    float3 vColour = vDiffuseColour;

    #ifdef DIFFUSE_LIGHTING
    float fDiffuse = saturate(dot(vLightDirView, vNormalView));
    vColour *= (fDiffuse + fAmbient);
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