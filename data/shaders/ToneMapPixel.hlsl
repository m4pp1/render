// see ToneMap.cpp for HABLE definition

#include "Lighting.hlsl"

Texture2D    g_colourTexture : register(t0);
SamplerState g_colourSampler : register(s0);

cbuffer cbEffect : register(b4)
{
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

#ifdef HABLE
    colour.rgb *= ExposureBias;

    float3 whiteScale = 1.0f / ToneMap(W);
    colour.rgb *= whiteScale;
#endif

    return colour;
}
