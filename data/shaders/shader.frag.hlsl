//#version 450
//#extension GL_ARB_separate_shader_objects : enable
#include "Lighting.hlsl"

struct PSInput
{
    float4 gl_Position;
    [[vk::location(0)]] float4 fragColor;
    [[vk::location(1)]] float2 fragTexCoord;

    #if defined(LIGHTING) || defined(USE_POSITION_AS_NORMAL)
    [[vk::location(2)]] float3 vNormal      : NORMAL;
    #ifdef HAS_TANGENTS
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
[[vk::binding(0, 1)]] cbuffer cbPerObjectMaterial : register(b2)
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
// set 1 is the Material set (ie. MaterialDescriptorSetBinding_FragDiffuseTexture, DescriptorSet_Material)
[[vk::binding(1, 1)]] Texture2D diffuseTexture;
[[vk::binding(1, 1)]] sampler2D diffuseSampler;

//layout(set = 1, binding = 2) uniform sampler2D normalSampler;

struct PSOutput
{
    [[vk::location(0)]] float4 outColor;
};

PSOutput main(PSInput Input)
{
    PSOutput Output;

    float4 colour;
    //vDiffuseColour = vec4(fragColor, 1.0);
    //vDiffuseColour = vec4(fragTexCoord, 0.0, 1.0);
    colour = Input.fragColor * diffuseTexture.Sample(diffuseSampler, Input.fragTexCoord);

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
