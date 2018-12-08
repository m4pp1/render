#include "Lighting.hlsl"
#include "WaterCommon.hlsli"
#include "VulkanBindings.hlsl"

#define STRIPPED_DOWN

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + 4, DescriptorSet_Material) cbuffer cbData : register(b4)
{
    float3      g_colourMul;
    float       g_padding;
    float4      g_specular;
    float       g_inlandLumBoost;
    float2      g_oneOverScreenSize;
    float       g_refractScale;
    float       g_distScaleDiv;
};

struct PixelOut
{
    float4 colour : SV_TARGET0;
#ifdef STRIPPED_DOWN // no deferred rendering yet
#else
    float4 normal : SV_TARGET1;
#endif
};

#ifdef STRIPPED_DOWN
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   Texture2D    g_backgroundTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   SamplerState g_backgroundSampler : register(s0);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)   Texture2D    g_depthTexture : register(t1);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)   SamplerState g_depthSampler : register(s1);
#else
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   Texture2D    g_backgroundTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   SamplerState g_backgroundSampler : register(s0);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)   Texture2D    g_depthTexture : register(t1);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)   SamplerState g_depthSampler : register(s1);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 2, DescriptorSet_Material)   Texture2D    g_waterColourTexture : register(t2);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 2, DescriptorSet_Material)   SamplerState g_waterColourSampler : register(s2);
#endif

PixelOut main(WaterVertexToPixel input)
{
    input.normal = normalize(input.normal);

    float4 screenPos = input.pos;
    screenPos.xy *= g_oneOverScreenSize;

    // calculate blend
//#ifdef STRIPPED_DOWN // no depth texture for now. 1/ we can't read depth 2/ it's not linearised yet
//    float distScale = 1.0f;
//#else
    float terrainDepth = g_depthTexture.Sample(g_depthSampler, screenPos.xy).r;
    float waterDepth = input.posView.z;
    float distScale = terrainDepth - waterDepth;
    distScale = saturate(distScale / g_distScaleDiv);
//#endif

    // refraction
    float2 proj = screenPos.xy;
    float2 refract = (input.normal.xz * g_oneOverScreenSize) * g_refractScale * distScale;
    float2 refractPos = proj + refract;

    // colour and lighting
    float4 background = g_backgroundTexture.Sample(g_backgroundSampler, refractPos);
#ifdef STRIPPED_DOWN // we can't supply custom texture inputs to render passes yet
    float4 water = float4(0, 0, 1, 0);
#else
    float4 water = g_waterColourTexture.Sample(g_waterColourSampler, input.uv) * float4(g_colourMul, 1);
#endif

    float3 refractColour = ApplyLighting(
        input.posView.xyz,
        input.normal,
        water.rgb,
        g_specular.rgb,
        g_specular.a);

    PixelOut output;
#ifdef STRIPPED_DOWN
    output.colour.rgb = background.rgb;
    output.colour.a = 1.0f;
#else
    output.colour.rgb = (background.rgb * (1.0f - distScale)) + (water.rgb * distScale);
    output.colour.a = 1.0f;
    output.normal = float4(input.normal, 1);
#endif

    return output;
}