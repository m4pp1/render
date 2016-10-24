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
    //float4        g_vObjectColor        : packoffset(c0);

    float4  g_vDiffuseColour    : packoffset(c0);

    float3  g_vMatSpecularColour   : packoffset(c1);
    float   g_vMatSpecularShininess: packoffset(c1.w);

    /*
    float3  g_vSpotColour       : packoffset(c2);
    float   g_fPadding          : packoffset(c2.w)

    float3  g_vSpotPosition     : packoffset(c3);
    float   g_fSpotRadius       : packoffset(c3.w);
    */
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

    #ifdef SPECULAR_LIGHTING
    float3 vPositionView : TEXCOORD1;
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
    colour = colour * g_vDiffuseColour;
    #endif

    #ifdef VERTEX_COLOURS
    colour = colour * Input.vColour;
    #endif

    #ifdef LIGHTING
    float fLighting = g_fAmbient;

    #ifdef DIFFUSE_LIGHTING
    float fDiffuse = saturate(dot(g_vLightDir, Input.vNormal));
    fLighting += fDiffuse;
    #endif

    colour.rgb *= fLighting;

    #ifdef SPECULAR_LIGHTING
    float3 lightVector = g_vLightDir; // or spotPos - position
    float3 viewVector = normalize(Input.vPositionView);
    float3 halfVector = normalize(viewVector + lightVector);

    float attenuation = 1.0f; // float attenuation = saturate(1.0 - length(lightVector)/spotRadius); lightVector = normalize(lightVector);

    float fSpecular = pow(
        saturate(dot(halfVector, Input.vNormal)),
        g_vMatSpecularShininess);// *matSpecular;
    
    colour.rgb += (g_vMatSpecularColour * fSpecular);
    #endif

    //colour = float4(Input.vNormal, 1);
    #endif

    return colour;
}