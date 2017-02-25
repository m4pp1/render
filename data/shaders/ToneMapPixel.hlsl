// see ToneMap.cpp for HABLE definition

#include "Lighting.hlsl"

Texture2D    g_colourTexture : register(t0);
SamplerState g_colourSampler : register(s0);

#ifdef DYNAMIC_EXPOSURE
Texture2D    g_downscaleTexture : register(t1);
SamplerState g_downscaleSampler : register(s1);
#endif

cbuffer cbEffect : register(b4)
{
    float   MaxLum;
    float   LumContrib;
#ifdef HABLE
    float   A, B, C, D, E, F;
    float   ExposureBias;
    float   W;
#else
    float   a, b, c, d;
#endif
};

struct PS_INPUT
{
    float4  pos : SV_POSITION;
    float2  uv : TEXCOORD0;
};

#ifdef DYNAMIC_EXPOSURE
static const float3 LUM_CONVERT = float3(0.299f, 0.587f, 0.114f);

float GetLuminance()
{
    float3 colour = g_downscaleTexture.Sample(g_downscaleSampler, float2(0.5f, 0.5f));
    float lum = dot(colour, LUM_CONVERT);

    return lum / MaxLum;
}
#endif

float3 ToneMap(float3 x)
{
#ifdef HABLE
    float3 y = ((x*(A*x + C*B) + D*E) / (x*(A*x + B) + D*F)) - E / F;
    return y;//pow(y, 1.0f / 2.2f);
#else
    // stevem reply to https://mynameismjp.wordpress.com/2010/04/30/a-closer-look-at-tone-mapping/
    return (x * (a * x + b)) / (x * (a * x + c) + d);
#endif
}

float4 main(PS_INPUT Input) : SV_TARGET
{
    float4 colour = g_colourTexture.Sample(g_colourSampler, Input.uv);

    colour.rgb = ToneMap(colour.rgb);

#ifdef DYNAMIC_EXPOSURE
    float luminance = min(1.0f, GetLuminance());

    luminance = (luminance * LumContrib) + (1.0f - LumContrib);

    colour.rgb *= luminance;
#endif

#ifdef HABLE // tbh we should probably run this regardless
    colour.rgb *= ExposureBias;

    float3 whiteScale = 1.0f / ToneMap(W);
    colour.rgb *= whiteScale;
#endif

    return colour;
}
