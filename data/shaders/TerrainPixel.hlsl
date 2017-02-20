#include "Lighting.hlsl"

struct PixelIn
{
    float4      pos     : SV_POSITION;
    float3      normal  : NORMAL;
    float       height  : TEXCOORD0;
};

Texture2D    g_colourTexture : register(t0);
SamplerState g_colourSampler : register(s0);

struct PS_OUTPUT
{
#ifdef DEFERRED_LIGHTING
    float4 diffuseColour    : SV_TARGET0;
    float4 specularColour   : SV_TARGET1;
    float4 normal           : SV_TARGET2;

#ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
    float4 position         : SV_TARGET3;
#endif

#else
    float4 finalColour      : SV_TARGET;
#endif
};

PS_OUTPUT main(PixelIn Input)
{
    PS_OUTPUT output;
    float4 colour = g_colourTexture.Sample(g_colourSampler, float2(Input.height, 0));

#ifdef DEFERRED_LIGHTING
    output.diffuseColour = colour;

    float specular = 0.05f;
    output.specularColour = float4(specular, specular, specular, 1);

    output.normal = PackNormal(Input.normal);
#else
    output.finalColour = colour;
#endif

    return output;
}
