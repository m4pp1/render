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

    float4 g_vEyeWorldPos : packoffset(c2);
    matrix g_mView : packoffset(c4);
};

cbuffer cbPerFrame : register(b1)
{
    float3        g_vLightDir           : packoffset(c0);
    float         g_fAmbient            : packoffset(c0.w);
};

//--------------------------------------------------------------------------------------
// Textures and Samplers
//--------------------------------------------------------------------------------------

// for texture/samplers, see 'TextureSlot' enum

#ifdef DIFFUSE_TEXTURE
Texture2D    g_txDiffuse : register(t0);
SamplerState g_samDiffuse : register(s0);
#endif

#ifdef NORMAL_TEXTURE
Texture2D    g_txNormal : register(t1);
SamplerState g_samNormal : register(s1);
#endif

#ifdef CLUNKY_HEIGHTMAP
Texture2D    g_txHeight : register(t2);
SamplerState g_samHeight : register(s2);
#endif

//--------------------------------------------------------------------------------------
// Input / Output structures
//--------------------------------------------------------------------------------------
struct PS_INPUT // TODO: it sucks we have to duplciate this in SimpleVertex and SimplePixel
{
    #ifdef LIGHTING
    float3 vNormal      : NORMAL;
    float3 vBiNormal    : BINORMAL;
    float3 vTangent     : TANGENT;
    #endif

    #if defined(DIFFUSE_TEXTURE) || defined(NORMAL_TEXTURE)
    float2 vTexcoord    : TEXCOORD0;
    #endif

    #ifdef SPECULAR_LIGHTING
    float3 vPositionView : TEXCOORD1;
    #endif

    #ifdef VERTEX_COLOURS
    float4 vColour      : COLOR0;
    #endif

    #ifdef CLUNKY_HEIGHTMAP
    float2 vTexcoordT : TEXCOORD2;
    float2 vTexcoordB : TEXCOORD2;
    float2 vTexcoordL : TEXCOORD3;
    float2 vTexcoordR : TEXCOORD4;
    #endif
};

//--------------------------------------------------------------------------------------
// Pixel Shader
//--------------------------------------------------------------------------------------
float4 main(PS_INPUT Input) : SV_TARGET
{
    float4 colour = float4(1,1,1,1);

    #ifdef DIFFUSE_TEXTURE
    colour = g_txDiffuse.Sample(g_samDiffuse, Input.vTexcoord);
    #endif

    #ifdef OBJECT_COLOUR
    colour = colour * g_vDiffuseColour;
    #endif

    #ifdef VERTEX_COLOURS
    colour = colour * Input.vColour;
    #endif

    #ifdef LIGHTING
    float fLighting = g_fAmbient;

    #ifdef CLUNKY_HEIGHTMAP
    float fHeight = g_txHeight.Sample(g_samHeight, Input.vTexcoord).r; // forced to use UV0 for now
#if 0
    fHeight = (fHeight - 0.5f) * 1.0f;
    Input.vNormal = normalize(Input.vNormal + (g_vLightDir * fHeight)); // push normal towards light
#elif 0
    Input.vNormal *= fHeight;
#else
    float fHeightT = g_txHeight.Sample(g_samHeight, Input.vTexcoordT).r;
    float fHeightB = g_txHeight.Sample(g_samHeight, Input.vTexcoordB).r;
    float fHeightL = g_txHeight.Sample(g_samHeight, Input.vTexcoordL).r;
    float fHeightR = g_txHeight.Sample(g_samHeight, Input.vTexcoordR).r;
    float fHeightC = fHeight;

    #if 0 // debug:
    fHeightT = 0;//Input.vTexcoord.y;
    fHeightB = 0;// Input.vTexcoord.y + 1.0f / 672.0f;//g_txHeight.Sample(g_samHeight, Input.vTexcoordB).r;
    fHeightL = Input.vTexcoord.x;
    fHeightR = pow(Input.vTexcoord.x + 1.0f / 259.0f, 0.4f);
    #endif

    #if 1
    Input.vNormal.x = fHeightR - fHeightL;//(fHeightL - fHeightC) + (fHeightC - fHeightR);
    Input.vNormal.z = fHeightT - fHeightB;//(fHeightT - fHeightC) + (fHeightC - fHeightB);
    Input.vNormal.y = sqrt(
        (Input.vNormal.y * Input.vNormal.y) +
        (Input.vNormal.x * Input.vNormal.x));
    Input.vNormal = normalize(Input.vNormal);
    Input.vNormal = mul(Input.vNormal, g_mView);
    #elif 0
    float3 tangent  = Input.vTangent  * (fHeightR - fHeightL);
    float3 binormal = Input.vBiNormal * (fHeightB - fHeightT);
    Input.vNormal.xyz = normalize(cross(tangent, binormal));
    #else
    float3 va = /*normalize(float3(1, fHeightT - fHeightB, 0));*/normalize(float3(1, 0, fHeightT - fHeightB));
    float3 vb = /*normalize(float3(0, fHeightL - fHeightR, 0));*/normalize(float3(0, 1, fHeightL - fHeightR));
    Input.vNormal.xyz = normalize(cross(va, vb));
    #endif
#endif
    #endif

    #ifdef NORMAL_TEXTURE
    float3 vBump = g_txNormal.Sample(g_samNormal, Input.vTexcoord); // forced to use UV0 for now

    // texture scale to normal scale
    vBump = (vBump * 2.0f) - 1.0f;
    // transform texture space to world space
    Input.vNormal =
        vBump.x * Input.vTangent +
        vBump.y * Input.vBiNormal +
        vBump.z * Input.vNormal;
    Input.vNormal = normalize(Input.vNormal);
    #endif

    #ifdef DIFFUSE_LIGHTING
    float fDiffuse = saturate(dot(g_vLightDir, Input.vNormal));
    fLighting += fDiffuse;
    #endif

    colour.rgb *= fLighting;

    #if defined(SPECULAR_LIGHTING) && 1

    //if (fDiffuse > 0) // needed? (yup, otherwise we specular light the backface)
    {
    #ifdef TANGENT_SPACE_LIGHTING
        // this does use tangent space lighting, 
        // but also (per link below and it's wikipedia link) uses the the blinn-phong shading model, which uses half vectors
        float3 lightVector = g_vLightDir; // or spotPos - position
        float3 viewVector = normalize(Input.vPositionView);
        float3 halfVector = normalize(viewVector + lightVector);/*reflect(-lightVector, Input.vNormal);*/

        float attenuation = 1.0f; // float attenuation = saturate(1.0 - length(lightVector)/spotRadius); lightVector = normalize(lightVector);

        float fSpecular = pow(
            saturate(dot(halfVector, Input.vNormal)),
            g_vMatSpecularShininess);
    #else
        // additional ref, per http://stackoverflow.com/questions/26639402/specular-reflection-in-hlsl
        
        float3 vertexToEye = normalize(g_vEyeWorldPos - Input.vPositionView);

        #if 1 // Blinn–Phong
        float3 L = g_vLightDir; // nb. not negated. so presumably my light vector is wrong
        float3 halfVector = normalize(L + vertexToEye);
        float fSpecular = saturate(dot(Input.vNormal, halfVector));
        #else // full Phong (reflect() is expensive)
        float3 lightReflect = normalize(reflect(-g_vLightDir, Input.vNormal));
        float fSpecular = saturate(dot(vertexToEye, lightReflect));
        #endif

        fSpecular = pow(fSpecular, g_vMatSpecularShininess);
    #endif

        colour.rgb += (g_vMatSpecularColour * fSpecular);
    }

    #endif

//colour = float4(Input.vNormal, 1);
    #endif

    return colour;
}