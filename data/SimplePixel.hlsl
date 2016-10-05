//--------------------------------------------------------------------------------------
// File: BasicHLSL11_PS.hlsl
//
// The pixel shader file for the BasicHLSL11 sample.  
// 
// Copyright (c) Microsoft Corporation. All rights reserved.
//--------------------------------------------------------------------------------------

//--------------------------------------------------------------------------------------
// Globals
//--------------------------------------------------------------------------------------
cbuffer cbPerObject : register(b0)
{
    float4        g_vObjectColor        : packoffset(c0);
};

cbuffer cbPerFrame : register(b1)
{
    float3        g_vLightDir           : packoffset(c0);
    float         g_fAmbient            : packoffset(c0.w);
};

//--------------------------------------------------------------------------------------
// Textures and Samplers
//--------------------------------------------------------------------------------------

#ifdef DIFFUSE
Texture2D    g_txDiffuse : register(t0);
SamplerState g_samLinear : register(s0);
#endif

//--------------------------------------------------------------------------------------
// Input / Output structures
//--------------------------------------------------------------------------------------
struct PS_INPUT
{
//    float3 vNormal      : NORMAL;
#ifdef DIFFUSE
    float2 vTexcoord    : TEXCOORD0;
#endif
};

//--------------------------------------------------------------------------------------
// Pixel Shader
//--------------------------------------------------------------------------------------
float4 main(PS_INPUT Input) : SV_TARGET
{
#ifdef DIFFUSE
    return g_txDiffuse.Sample(g_samLinear, Input.vTexcoord);
/*
    float4 vDiffuse = g_txDiffuse.Sample(g_samLinear, Input.vTexcoord);

    float fLighting = saturate(dot(g_vLightDir, Input.vNormal));
    fLighting = max(fLighting, g_fAmbient);

    return vDiffuse * fLighting;
*/
#else
    return float4(1,1,1,1);
#endif
}