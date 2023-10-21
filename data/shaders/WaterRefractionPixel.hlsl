// water pass 1: refraction
// - refractTarget is the water pass output texture
// - we've already fullscreen copied in the 'lit geometry'
// - we now render just the water geometry
//   using samples from 'lit geometry' with uv offset from surface normal

#include "CommonPixel.hlsl"
#include "WaterShared.hlsl"
#include "Lighting.hlsl"

#define STRIPPED_DOWN // hmm, normal writes for a transparent is kinda optimistic ;P

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + 4, DescriptorSet_Material) cbuffer cbData : register(b4)
{
    WaterNormalFragment g_waterNormalFragment;

    float3      g_colourMul;
    float       g_padding;

    float4      g_specular;

    float2      g_oneOverScreenSize;
    float       g_inlandLumBoost;
    float       g_refractScale;
    float       g_distScaleDiv;

    float       g_waterBlendBias;
    float3      g_padding2;
};

struct PixelOut
{
    float4 colour : SV_TARGET0;
#ifdef STRIPPED_DOWN // no deferred rendering yet
#else
    float4 normal : SV_TARGET1;
#endif
};

VK_BINDING(SLOT_FRAG + 0, DescriptorSet_Material)   Texture2D    g_backgroundTexture : register(t2);
VK_BINDING(SLOT_FRAG + 0, DescriptorSet_Material)   SamplerState g_backgroundSampler : register(s2);

VK_BINDING(SLOT_FRAG + 1, DescriptorSet_Material)   Texture2D    g_depthTexture : register(t3);
VK_BINDING(SLOT_FRAG + 1, DescriptorSet_Material)   SamplerState g_depthSampler : register(s3);

VK_BINDING(SLOT_FRAG + 2, DescriptorSet_Material)   Texture2D    g_waterColourTexture : register(t4);
VK_BINDING(SLOT_FRAG + 2, DescriptorSet_Material)   SamplerState g_waterColourSampler : register(s4);

PixelOut main(WaterVertexToPixel input)
{
#ifdef WATER_PER_PIXEL_NORMAL
    float3 normal = FragmentSampleWaterNormal(g_waterNormalFragment, input.baseUV, g_mView);
#else
    float3 normal = input.normal;
#endif

    float4 screenPos = input.pos;
    screenPos.xy *= g_oneOverScreenSize;

    // calculate 'distScale', which is used as both a refraction scale (?) and later a blend from distance between:
    // - depth sample from this screen space position (sea bed) 
    // - fragment position (water surface)
    // ie. we don't need any raymarching, we have the two positions already
    float terrainDepth = g_depthTexture.Sample(g_depthSampler, screenPos.xy).r;
#ifdef LINEARISE_DEPTH
    terrainDepth = GetLinearDepth(terrainDepth);
#endif
    float waterDepth = input.posView.z;
    float distScale = terrainDepth - waterDepth;
    distScale = saturate(distScale / g_distScaleDiv);

    // screen space refraction, based on distScale * fragment normal
    // ie. we are refracted more as we pass through more water (reduces distortion where water touches land)
    float2 proj = screenPos.xy;
    float2 refract = (input.normal.xz * g_oneOverScreenSize) * g_refractScale * distScale;
    float2 refractPos = proj + refract;

    // colour and lighting
    float4 background = g_backgroundTexture.Sample(g_backgroundSampler, refractPos);
    float4 water = g_waterColourTexture.Sample(g_waterColourSampler, input.scaledUV) * float4(g_colourMul, 1);

    float3 refractColour = ApplyLighting(
        g_lighting,
        input.posView.xyz,
        input.normal,
        water.rgb,
        g_specular.rgb,
        g_specular.a);

    // tinker with the blending
    float waterBlend = distScale;

#if 0 // use same fresenel term as reflection
    float fresnelBias = 0.2f;
    float fresnelPow = 5.0f;
    waterBlend = 1.0f - waterBlend;
    waterBlend = max(fresnelBias + (1.0 - fresnelBias) * pow(waterBlend, fresnelPow), 0.0);
    waterBlend = 1.0f - waterBlend;
#elif 0 // just force in some more water
    waterBlend = saturate(waterBlend + g_waterBlendBias);
#endif

    water = float4(g_colourMul, 1.0f); // TODO: #watersurfacebug: we don't use the texture or any lighting, this has presumably been broken for ages

    //water *= waterBlend; // darken by depth?

    // blend between 
    // - background colour sample from (screen space) refracted position 
    // - water colour (this is a texture, but should probably be a sky sample)
    // based on distScale (ie. the amount of water we've passed through, more water = more opaque)
    PixelOut output;
    output.colour.rgb = (background.rgb * (1.0f - waterBlend)) + (water.rgb * waterBlend);
    output.colour.a = 1.0f;
#ifdef STRIPPED_DOWN
#else
    output.normal = float4(input.normal, 1);
#endif

    return output;
}