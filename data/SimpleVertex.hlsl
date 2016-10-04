//--------------------------------------------------------------------------------------
// File: BasicHLSL11_VS.hlsl
//
// The vertex shader file for the BasicHLSL11 sample.  
// 
// Copyright (c) Microsoft Corporation. All rights reserved.
//--------------------------------------------------------------------------------------

//--------------------------------------------------------------------------------------
// Globals
//--------------------------------------------------------------------------------------
cbuffer cbPerObject : register(b0)
{
    matrix        g_mWorldViewProjection    : packoffset(c0);
    matrix        g_mWorld                  : packoffset(c4);
};

//--------------------------------------------------------------------------------------
// Input / Output structures
//--------------------------------------------------------------------------------------
struct VS_INPUT
{
    float4 vPosition    : POSITION;
//    float3 vNormal      : NORMAL;
    float2 vTexcoord    : TEXCOORD0;
};

struct VS_OUTPUT
{
//    float3 vNormal      : NORMAL;
    float2 vTexcoord    : TEXCOORD0;
    float4 vPosition    : SV_POSITION;
    float4 vSize        : PSIZE; // http://answers.unity3d.com/questions/807548/how-do-i-use-psize-in-a-unity-454-shader.html (tbh, didn't help)
};

//--------------------------------------------------------------------------------------
// Vertex Shader
//--------------------------------------------------------------------------------------
VS_OUTPUT main(VS_INPUT Input)
{
    VS_OUTPUT Output;

#if 1
    Output.vPosition = mul(Input.vPosition, g_mWorldViewProjection);
    Output.vTexcoord = Input.vTexcoord;
    /*
    Output.vNormal = mul(Input.vNormal, (float3x3)g_mWorld);
    */ 
#else
    Output.vPosition = Input.vPosition;
#endif

    float size = 1.0f;
    Output.vSize = float4(size, size, size, size);

    return Output;
}