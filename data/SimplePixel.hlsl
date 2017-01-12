#include "Lighting.hlsl"

//--------------------------------------------------------------------------------------
// Globals
//--------------------------------------------------------------------------------------
cbuffer cbPerFrame : register(b0)
{
    matrix  g_mInvView              : packoffset(c0);
};

cbuffer cbPerObjectGeneric : register(b1)
{
}

cbuffer cbPerObjectMaterial : register(b2)
{
    float4  g_vAmbientColour        : packoffset(c0);
    float4  g_vDiffuseColour        : packoffset(c1);

    float3  g_vMatSpecularColour    : packoffset(c2);
    float   g_vMatSpecularShininess : packoffset(c2.w);

    float   g_fReflectivity         : packoffset(c3.x);
};

//--------------------------------------------------------------------------------------
// Textures and Samplers
//--------------------------------------------------------------------------------------

// for texture/samplers, see 'TextureSlot' enum

#ifdef DIFFUSE_TEXTURE
Texture2D    g_diffuseTexture : register(t0);
SamplerState g_diffuseSampler : register(s0);
#endif

#ifdef NORMAL_TEXTURE
Texture2D    g_normalTexture : register(t1);
SamplerState g_normalSampler : register(s1);
#endif

#ifdef SPECULAR_TEXTURE
Texture2D    g_specularTexture : register(t2);
SamplerState g_specularSampler : register(s2);
#endif

#ifdef HEIGHTMAP_TEXTURE
Texture2D    g_heightTexture : register(t3);
SamplerState g_heightSampler : register(s3);
#endif

#ifdef REFLECT_TEXTURE
TextureCube  g_reflectTexture : register(t4);
SamplerState g_reflectSampler : register(s4);
#endif

//--------------------------------------------------------------------------------------
// Input / Output structures
//--------------------------------------------------------------------------------------
struct PS_INPUT // TODO: it sucks we have to duplciate this in SimpleVertex and SimplePixel
{
    #if defined(LIGHTING) || defined(USE_POSITION_AS_NORMAL)
    float3 vNormal      : NORMAL;
    #ifdef HAS_TANGENTS_AND_BINORMAL
    float3 vBiNormal    : BINORMAL;
    float3 vTangent     : TANGENT;
    #endif
    #endif

    #ifdef HAS_UV_CHANNEL_0
    float2 vTexCoord0   : TEXCOORD0;
    #endif

    #ifdef HAS_UV_CHANNEL_1
    float2 vTexCoord1   : TEXCOORD1;
    #endif

    #ifdef HAS_UV_CHANNEL_2
    float2 vTexCoord2   : TEXCOORD2;
    #endif

    #ifdef SPECULAR_LIGHTING
    float3 vPositionView : TEXCOORD3;
    #endif

    #ifdef HEIGHTMAP_TEXTURE
    float2 vTexCoordT : TEXCOORD4;
    float2 vTexCoordB : TEXCOORD5;
    float2 vTexCoordL : TEXCOORD6;
    float2 vTexCoordR : TEXCOORD7;
    #endif

    #ifdef VERTEX_COLOURS
    float4 vColour      : COLOR0;
    #endif
};

struct PS_OUTPUT
{
#ifdef DEFERRED_LIGHTING
    float4 diffuseColour    : SV_TARGET0;
    float4 specularColour   : SV_TARGET1;
    float4 normal           : SV_TARGET2;

    #ifdef DEFERRED_LIGHTING_SEPARATE_LINEAR_DEPTH_BUFFER
    float  depth            : SV_TARGET3;
    #endif

    #ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
        #ifdef DEFERRED_LIGHTING_SEPARATE_LINEAR_DEPTH_BUFFER
        float4 position         : SV_TARGET4;
        #else
        float4 position         : SV_TARGET3; // cant leave gaps in targets list
        #endif
    #endif

#else
    float4 finalColour      : SV_TARGET;
#endif
};

//--------------------------------------------------------------------------------------
// Helpers
//--------------------------------------------------------------------------------------
#ifdef REFLECT_TEXTURE
float3 Reflect(
    float3          vPositionView,
    float3          vNormalView)
{
    float3 vertexToEye = -normalize(-vPositionView); // double negative
    float3 lightReflect = normalize(reflect(vertexToEye, vNormalView));

    // transform reflect vector back to world space for the texture lookup
    lightReflect = mul(lightReflect, g_mInvView);

    return g_reflectTexture.Sample(g_reflectSampler, lightReflect).rgb * g_fReflectivity;
}
#endif

//--------------------------------------------------------------------------------------
// Pixel Shader
//--------------------------------------------------------------------------------------
void main(PS_INPUT Input, out PS_OUTPUT Output)
{
    #ifdef HEIGHTMAP_TEXTURE
    {
        // sample neighbours
        float fHeightT = g_heightTexture.Sample(g_heightSampler, Input.vTexCoordT).r;
        float fHeightB = g_heightTexture.Sample(g_heightSampler, Input.vTexCoordB).r;
        float fHeightL = g_heightTexture.Sample(g_heightSampler, Input.vTexCoordL).r;
        float fHeightR = g_heightTexture.Sample(g_heightSampler, Input.vTexCoordR).r;

        // calculate bump from neighbours
        float3 vBump;
        float scale = 0.7f;
        vBump.x = (fHeightR - fHeightL) * scale;
        vBump.y = (fHeightT - fHeightB) * scale;
        vBump.z = 1.0f - sqrt(
            (vBump.y * vBump.y) +
            (vBump.x * vBump.x));
        vBump = normalize(vBump);

        // transform texture space to world space
        Input.vNormal =
            vBump.x * Input.vTangent +
            vBump.y * Input.vBiNormal +
            vBump.z * Input.vNormal;
    }
    #endif

    #ifdef NORMAL_TEXTURE
    {
        float3 vBump = g_normalTexture.Sample(g_normalSampler, NORMAL_TEXTURE_TEXCOORD).xyz;

        // texture scale to normal scale
        vBump = (vBump * 2.0f) - 1.0f;

        // transform texture space to world space
        Input.vNormal =
            vBump.x * Input.vTangent +
            vBump.y * Input.vBiNormal +
            vBump.z * Input.vNormal;
        Input.vNormal = normalize(Input.vNormal);
    }
    #endif
    
    //

    float4 colour = float4(1, 1, 1, 1);

    #ifdef DIFFUSE_TEXTURE
    colour = g_diffuseTexture.Sample(g_diffuseSampler, DIFFUSE_TEXTURE_TEXCOORD);
    #endif

    #ifdef OBJECT_COLOUR
    colour *= g_vDiffuseColour;
    #endif

    #ifdef VERTEX_COLOURS
    colour *= Input.vColour;
    #endif

#ifdef DEFERRED_LIGHTING
    //
    // deferred lighting
    //

    // tbh: not really sure where this goes
    #ifdef REFLECT_TEXTURE
    colour.rgb += Reflect(Input.vPositionView, Input.vNormal);
    #endif

    // diffuse
    Output.diffuseColour = colour;

    // specular colour
    Output.specularColour.rgb = 1.0f;
    #ifdef SPECULAR_TEXTURE
    Output.specularColour.rgb *= g_specularTexture.Sample(g_specularSampler, SPECULAR_TEXTURE_TEXCOORD).rrr;
    #endif
    Output.specularColour.rgb *= g_vMatSpecularColour;

    // specular shininess (power)
    Output.specularColour.a = g_vMatSpecularShininess;

    // normal
    Output.normal = float4(Input.vNormal, 1.0f); // for now we'll just use DXGI_FORMAT_R32G32B32A32_FLOAT. ultimately: ((Input.vNormal + float3(1.0f)) / float3(0.5f)

    // depth
    #ifdef DEFERRED_LIGHTING_SEPARATE_LINEAR_DEPTH_BUFFER
    Output.depth = length(Input.vPositionView.z);
    #endif

    #ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
    //
    Output.position = float4(Input.vPositionView, 1);
    #endif
#else
    //
    // forward rendering code
    //

    float3 specColour = float3(1, 1, 1);

    #ifdef SPECULAR_TEXTURE
    specColour *= g_specularTexture.Sample(g_specularSampler, SPECULAR_TEXTURE_TEXCOORD).rrr;
    #endif

    #ifdef LIGHTING
    colour.rgb = ApplyLighting(
        Input.vPositionView,
        Input.vNormal,
        colour.rgb, // diffuse
        specColour,
        g_vMatSpecularShininess);
    #endif

    #ifdef REFLECT_TEXTURE
    colour.rgb += Reflect(Input.vPositionView, Input.vNormal);
    #endif

    Output.finalColour = colour;
#endif
}