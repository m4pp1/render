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

#ifdef DIFFUSE_TEXTURE
Texture2D    g_txDiffuse : register(t0);
SamplerState g_samLinear : register(s0);
#endif

//--------------------------------------------------------------------------------------
// Input / Output structures
//--------------------------------------------------------------------------------------
struct PS_INPUT
{
    #ifdef LIGHTING
    float3 vNormal      : NORMAL;
    #endif

    #ifdef DIFFUSE_TEXTURE
    float2 vTexcoord    : TEXCOORD0;
    #endif

    #ifdef VERTEX_COLOURS
    float4 vColour      : COLOR0;
    #endif
};

//--------------------------------------------------------------------------------------
// Pixel Shader
//--------------------------------------------------------------------------------------
float4 main(PS_INPUT Input) : SV_TARGET
{
    float4 colour = float4(1,1,1,1);

    #ifdef DIFFUSE_TEXTURE
    colour = g_txDiffuse.Sample(g_samLinear, Input.vTexcoord);
    #endif

    #ifdef OBJECT_COLOUR
    colour = colour * g_vObjectColor;
    #endif

    #ifdef VERTEX_COLOURS
    colour = colour * Input.vColour;
    #endif

    #ifdef LIGHTING
    float fLighting = saturate(dot(g_vLightDir, Input.vNormal));
    fLighting = max(fLighting, g_fAmbient);

    colour.rgb = colour.rgb * (g_fAmbient + fLighting);

    //colour = float4(Input.vNormal, 1);
    #endif

    return colour;
}