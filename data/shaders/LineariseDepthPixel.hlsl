#include "Lighting.hlsl"

Texture2D    g_depthTexture : register(t0);
SamplerState g_depthSampler : register(s0);

struct PS_INPUT
{
    float4  pos : SV_POSITION;
    float2  uv  : TEXCOORD0;
};

float4 main(PS_INPUT input) : SV_TARGET
{
    float depthNDC = g_depthTexture.Sample(g_depthSampler, input.uv).r;
    float linearDepth = GetLinearDepth(depthNDC);

	return float4(linearDepth, 0, 0, 0);
}