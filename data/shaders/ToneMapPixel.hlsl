// see ToneMap.cpp for HABLE definition

#include "VulkanBindings.hlsl"
#include "VulkanSemantics.hlsl"

#include "Lighting.hlsl" // TODO: do we need this?

#define TONEMAP_DEBUG // TODO: pass from cpp, we need to support >1 define first :P
#define DYNAMIC_EXPOSURE // as above

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)  Texture2D    g_colourTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)  SamplerState g_colourSampler : register(s0);

#ifdef DYNAMIC_EXPOSURE
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)  Texture2D    g_downscaleTexture : register(t1);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)  SamplerState g_downscaleSampler : register(s1);
#endif

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + MaterialUniformSlot_Effect, DescriptorSet_Material) cbuffer cbEffect : register(b4)
{
    float   MaxLum;
    float   LumContrib;
#ifdef HABLE
    float   A, B, C, D, E, F;
    float   ExposureBias;
    float   W;
#else
    float   a, b, c, d;
#endif
};

struct PS_INPUT
{
    VK_LOCATION(0) float4  pos : SV_POSITION;
    VK_LOCATION(1) float2  uv  : TEXCOORD0;
};

#ifdef DYNAMIC_EXPOSURE
static const float3 LUM_CONVERT = float3(0.299f, 0.587f, 0.114f);

float GetLuminance()
{
    float3 colour = g_downscaleTexture.Sample(g_downscaleSampler, float2(0.5f, 0.5f)).rgb;
    float lum = dot(colour, LUM_CONVERT);

    return lum / MaxLum;
}
#endif

float3 ToneMap(float3 x)
{
#ifdef HABLE
    float3 y = ((x*(A*x + C*B) + D*E) / (x*(A*x + B) + D*F)) - E / F;
    return y;//pow(y, 1.0f / 2.2f);
#else
    // stevem reply to https://mynameismjp.wordpress.com/2010/04/30/a-closer-look-at-tone-mapping/
    return (x * (a * x + b)) / (x * (a * x + c) + d);
#endif
}

float3 ToneMapExposeAndWhiteBalance(float3 colour)
{
    colour.rgb = ToneMap(colour.rgb);

#ifdef DYNAMIC_EXPOSURE
    float luminance = min(1.0f, GetLuminance());

    luminance = (luminance * LumContrib) + (1.0f - LumContrib);

    colour.rgb *= luminance;
#endif

#ifdef HABLE // tbh we should probably run this regardless
    colour.rgb *= ExposureBias;

    float3 whiteScale = 1.0f / ToneMap(W);
    colour.rgb *= whiteScale;
#endif

    return colour;
}

struct Output
{
    float4  colour  : SV_TARGET0;
#ifdef TONEMAP_DEBUG
    float4  debug   : SV_TARGET1;
#endif
};

Output main(PS_INPUT Input)
{
    float4 colour = g_colourTexture.Sample(g_colourSampler, Input.uv);

    Output output;
    output.colour = float4(ToneMapExposeAndWhiteBalance(colour.rgb), 1);

#ifdef TONEMAP_DEBUG
    float2 uv = Input.uv;
    float debugTone = ToneMapExposeAndWhiteBalance(float3(uv.x, uv.x, uv.x)).x; // get tonemap value for this x
    float debugOut  = ((1.0f - uv.y) < debugTone) ? 1 : 0; // set white if below for this y

    float thresh = 0.05f;
    if (uv.x < thresh || uv.y < thresh || uv.x > 1.0f - thresh || uv.y > 1.0f - thresh)
        debugOut = 1.0f;

    debugOut *= 0.2f; // atow we're blending full screen, so tone it down a bit ;P
    output.debug = float4(debugOut, debugOut, debugOut, debugOut);
#endif

    return output;
}
