#include "Lighting.hlsl"
#include "VulkanBindings.hlsl"
#include "VulkanSemantics.hlsl"
#include "PushConstants.hlsl"   // necessary?

//--------------------------------------------------------------------------------------
// Globals
//--------------------------------------------------------------------------------------
/*LEGACY? cbuffer cbPerFrame : register(b0)
{
    float4x4    g_matInvProjection      : packoffset(c0);
};*/

//--------------------------------------------------------------------------------------
// Textures and Samplers
//--------------------------------------------------------------------------------------
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material) Texture2D    g_diffuseTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material) SamplerState g_diffuseSampler : register(s0);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material) Texture2D    g_specularTexture : register(t1);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material) SamplerState g_specularSampler : register(s1);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 2, DescriptorSet_Material) Texture2D    g_normalTexture : register(t2);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 2, DescriptorSet_Material) SamplerState g_normalSampler : register(s2);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 3, DescriptorSet_Material) Texture2D    g_depthTexture : register(t3);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 3, DescriptorSet_Material) SamplerState g_depthSampler : register(s3);

//--------------------------------------------------------------------------------------
// Input / Output structures
//--------------------------------------------------------------------------------------
struct PSInput
{
    /*location not needed*/                     float4 vPosition    : SV_POSITION;

    VK_LOCATION(EVulkanLayout_TexCoord0)        float2 vUV          : TEXCOORD0;
    VK_LOCATION(EVulkanLayout_TexCoord1)        float3 vViewRay     : TEXCOORD1;
};

struct PSOutput
{
    float4 finalColour : SV_TARGET0;
    #ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
    float4 position    : SV_TARGET1;
    #endif
};

//--------------------------------------------------------------------------------------
// Pixel Shader
//--------------------------------------------------------------------------------------
PSOutput main(PSInput Input)
{
    // sample from our MRT inputs
    float4 diffuse  = g_diffuseTexture.Sample(  g_diffuseSampler,  Input.vUV);
    float4 specular = g_specularTexture.Sample( g_specularSampler, Input.vUV);
    float3 normal   = g_normalTexture.Sample(   g_normalSampler,   Input.vUV).xyz; // TODO: any normal unpacking here
    float  depthNDC = g_depthTexture.Sample(    g_depthSampler,    Input.vUV).r;

    normal = UnpackNormal(normal);
    normal = normalize(normal);

    specular.a = UnpackSpecPower(specular.a);

    // reconstruct position
    float linearDepth = GetLinearDepth(depthNDC);

#ifdef WORLD_SPACE_INTER_IN_PS // see vertex shader
    float3 positionVS = Input.vViewRay; // the vViewRay was actually the position
    Input.vViewRay = float3(positionVS.xy / positionVS.z, 1.0f);
#endif

    float3 vPositionView = Input.vViewRay * linearDepth;

    // lighting
    float3 colour = ApplyLighting(
        vPositionView,
        normal,
        diffuse.rgb,
        specular.rgb,
        specular.a);

#if defined(WORLD_SPACE) && 0 // debug to check backfaces (and background) aren't getting this shader run on them
    float lum = 0.1f;
    colour = float3(lum, lum, lum);
#endif


    // final 
    PSOutput ret;

    ret.finalColour = float4(colour, 1.0f); // or maybe: a = diffuse.a?

    #ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
    ret.position = float4(vPositionView,0);
    #endif

    //ret.finalColour.rgb = specular.rgb;
    //ret.finalColour.rgb = diffuse.rgb;
    //ret.finalColour.rgb = normal;
    //ret.finalColour.rgb = linearDepth / 1000.0f;

    return ret;
}
