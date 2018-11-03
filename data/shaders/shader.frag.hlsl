//#version 450
//#extension GL_ARB_separate_shader_objects : enable
#include "VulkanBindings.hlsl"
#include "Lighting.hlsl"

struct PSInput
{
    float4 gl_Position;
    [[vk::location(0)]] float4 fragColor;

    #ifdef HAS_UV_CHANNEL_0
    [[vk::location(12)]] float2 vTexCoord0  : TEXCOORD0;
    #endif

    #ifdef HAS_UV_CHANNEL_1
    [[vk::location(13)]] float2 vTexCoord1  : TEXCOORD1;
    #endif

    #if defined(LIGHTING) || defined(USE_POSITION_AS_NORMAL)
    [[vk::location(2)]] float3 vNormal      : NORMAL;
    #ifdef HAS_TANGENTS_AND_BINORMALS
    [[vk::location(3)]] float3 vBiNormal    : BINORMAL;
    [[vk::location(4)]] float3 vTangent     : TANGENT;
    #endif
    #endif

    #if defined(LIGHTING) // deferred lighting needs vPositionView.z to write to LinearDepth. forward needs it for specular and point lights
    [[vk::location(5)]] float3 vPositionView : TEXCOORD3;
    #endif
};

// binding,set
// set 1 is the Material set (ie. MaterialDescriptorSetBinding_FragMaterialUniforms, DescriptorSet_Material)
[[vk::binding(MaterialDescriptorSetBinding_FragMaterialUniforms, DescriptorSet_Material)]] cbuffer cbPerObjectMaterial : register(b2)
{
    float4  g_vAmbientColour        : packoffset(c0);
    float4  g_vDiffuseColour        : packoffset(c1);

    float3  g_vMatSpecularColour    : packoffset(c2);
    float   g_vMatSpecularShininess : packoffset(c2.w);

    float   g_fReflectivity         : packoffset(c3.x);
    float   g_fDetailPower          : packoffset(c3.y);
    float   g_fDetailRange          : packoffset(c3.z);

    float2  g_vDetailTile0          : packoffset(c4.x);
    float2  g_vDetailTile1          : packoffset(c4.z);
    float2  g_vDetailTile2          : packoffset(c5.x);
};

// binding,set
// set 1 is the Material set (ie. MaterialDescriptorSetBinding_FragDiffuseTexture + MaterialSlotID_Diffuse0, DescriptorSet_Material)
#ifdef DIFFUSE_TEXTURE
[[vk::binding(MaterialDescriptorSet_DiffuseTexture, DescriptorSet_Material)]] Texture2D     g_diffuseTexture;
[[vk::binding(MaterialDescriptorSet_DiffuseTexture, DescriptorSet_Material)]] sampler2D     g_diffuseSampler;
#endif

#ifdef NORMAL_TEXTURE
// set 1 is the Material set (ie. MaterialDescriptorSetBinding_FragDiffuseTexture + MaterialSlotID_Normal0, DescriptorSet_Material)
[[vk::binding(MaterialDescriptorSet_NormalTexture, DescriptorSet_Material)]] Texture2D     g_normalTexture;
[[vk::binding(MaterialDescriptorSet_NormalTexture, DescriptorSet_Material)]] SamplerState  g_normalSampler;
#endif

struct PSOutput
{
    [[vk::location(0)]] float4 outColor;
};

float3 SampleNormal(Texture2D tex, SamplerState samp, float2 uv)
{
    float3 vBump = tex.Sample(samp, uv).xyz;
#ifdef NORMAL_TEXTURE_ALREADY_X2BIASED
    vBump = vBump.xyz;
#else
    vBump = vBump = (vBump * 2.0f) - 1.0f;
#endif
    return vBump;
}

PSOutput main(PSInput Input)
{
    PSOutput Output;

    #ifdef NORMAL_TEXTURE
    {
        float2 normalUV = NORMAL_TEXTURE_TEXCOORD;
        float3 vBump = SampleNormal(g_normalTexture, g_normalSampler, normalUV);

        // transform texture space to world space
        Input.vNormal =
            vBump.x * Input.vTangent +
            vBump.y * Input.vBiNormal +
            vBump.z * Input.vNormal;
        Input.vNormal = normalize(Input.vNormal);
    }
    #endif

    float4 colour = float4(1, 1, 1, 1);

#ifdef DIFFUSE_TEXTURE
    colour = g_diffuseTexture.Sample(g_diffuseSampler, DIFFUSE_TEXTURE_TEXCOORD);
#endif

    colour *= Input.fragColor;

#ifdef DIFFUSE_COLOUR
    colour *= g_vDiffuseColour;
#endif

#ifdef LIGHTING
    float3 vNormalView = Input.vNormal;
    colour.rgb = ApplyLighting(
        Input.vPositionView,
        vNormalView,
        colour.rgb,
        g_vMatSpecularColour,
        g_vMatSpecularShininess);
#endif

    Output.outColor = colour;

    return Output;
}
