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
    matrix        g_mWorld                  : packoffset(c4); // previous is matrix, so c offset is 4
    matrix        g_mWorldView              : packoffset(c8);
};

cbuffer cbPerFrame : register(b1)
{
    // unused
};

#ifdef SKINNING
cbuffer cbSkinning : register(b2)
{
    matrix      g_boneMatrix[64]; // MaxBoneMatrices
}
#endif

//--------------------------------------------------------------------------------------
// Input / Output structures
//--------------------------------------------------------------------------------------
struct VS_INPUT
{
    float4 vPosition    : POSITION;

    #ifdef LIGHTING
    float3 vNormal      : NORMAL;
    #endif

    #ifdef DIFFUSE_TEXTURE
    float2 vTexcoord    : TEXCOORD0;
    #endif

    #ifdef VERTEX_COLOURS
    float4 vColour      : COLOR0;
    #endif

    #ifdef SKINNING
    float4 vBlendIndices : BLENDINDICES;
    float4 vBlendWeights : BLENDWEIGHT;
    #endif
};

struct VS_OUTPUT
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

    float4 vPositionClip    : SV_POSITION;

    //float4 vSize        : PSIZE; // http://answers.unity3d.com/questions/807548/how-do-i-use-psize-in-a-unity-454-shader.html (tbh, didn't help)
};

//--------------------------------------------------------------------------------------
// Vertex Shader
//--------------------------------------------------------------------------------------
VS_OUTPUT main(VS_INPUT Input)
{
    VS_OUTPUT Output;

    Input.vPosition.w = 1.0f; // TODO: fix in ALL source data

    float4 outPosition;

    #ifdef SKINNING
    outPosition  = mul(Input.vPosition, g_boneMatrix[Input.vBlendIndices.x]) * Input.vBlendWeights.x;
    outPosition += mul(Input.vPosition, g_boneMatrix[Input.vBlendIndices.y]) * Input.vBlendWeights.y;
    outPosition += mul(Input.vPosition, g_boneMatrix[Input.vBlendIndices.z]) * Input.vBlendWeights.z;
    outPosition += mul(Input.vPosition, g_boneMatrix[Input.vBlendIndices.w]) * Input.vBlendWeights.w;
    #else
    outPosition = Input.vPosition;
    #endif

    #ifdef NO_WORLD_VIEW_PROJECTION_TRANSFORM
    Output.vPositionClip = outPosition;
    #else
    Output.vPositionClip = mul(outPosition, g_mWorldViewProjection);
    #endif

    #ifdef SPECULAR_LIGHTING
    Output.vPositionView = mul(outPosition, g_mWorldView);
    #endif

    #ifdef VERTEX_COLOURS
    Output.vColour = Input.vColour;
    #endif

    #ifdef DIFFUSE_TEXTURE
    Output.vTexcoord = Input.vTexcoord;
    #endif

    #ifdef LIGHTING
    Output.vNormal = normalize(mul(Input.vNormal, (float3x3)g_mWorldView)); // need normalize() in case of world matrix having scale in
    #endif

    //float size = 1.0f;
    //Output.vSize = float4(size, size, size, size);

    return Output;
}