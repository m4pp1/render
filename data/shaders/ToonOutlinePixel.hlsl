#include "CommonPixel.hlsl"

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)  Texture2D    g_colourTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)  SamplerState g_colourSampler : register(s0);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)  Texture2D    g_normalTexture : register(t1);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)  SamplerState g_normalSampler : register(s1);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 2, DescriptorSet_Material)  Texture2D    g_depthTexture : register(t2);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 2, DescriptorSet_Material)  SamplerState g_depthSampler : register(s2);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + MaterialUniformSlot_Effect, DescriptorSet_Material) cbuffer cbEffect : register(b4)
{
    float2  g_pixelSize;
    float   g_normalMult;
    float   g_depthMult;
    float   g_outlineThreshold;
};

struct PS_INPUT
{
    VK_LOCATION(0) float4  pos : SV_POSITION;
    VK_LOCATION(1) float2  uv  : TEXCOORD0;
};

static const float2 delta[8] =
{
    float2(-1,1),float2(1,-1),float2(-1,1),float2(1,1),
    float2(-1,0),float2(1,0),float2(0,-1),float2(0,1)
};

float neighbourSampleRGB(Texture2D tex, SamplerState samp, float2 uv)
{
    // sample centre
    float3 centre = tex.Sample(samp, uv).xyz;
    float factor = 0;

    // sample 4 neighbours (these could be non-dependant reads)
    for (int i = 0; i < 4; i++)
    {
        float3 t = UnpackNormal(tex.Sample(samp, uv + delta[i] * g_pixelSize).xyz);
        t -= centre;
        factor += dot(t, t);
    }

    return factor;
}

float depthSample(Texture2D tex, SamplerState samp, float2 uv)
{
    float depthNDC = tex.Sample(samp, uv).x;
    float depthLinear = GetLinearDepth(depthNDC);

    return depthLinear;
}

float neighbourSampleR(Texture2D tex, SamplerState samp, float2 uv)
{
    // sample centre
    float centre = depthSample(tex, samp, uv);
    float factor = 0;

    // sample 4 neighbours (these could be non-dependant reads)
    for (int i = 0; i < 4; i++)
    {
        float t = depthSample(tex, samp, uv + delta[i] * g_pixelSize);
        t -= centre;
        factor += dot(t, t);
    }

    return factor;
}

float4 main(PS_INPUT Input) : SV_TARGET
{
    float4 colour = g_colourTexture.Sample(g_colourSampler, Input.uv);

    float factor = 0;
    factor += neighbourSampleRGB(g_normalTexture, g_normalSampler, Input.uv) * g_normalMult;
    factor += neighbourSampleR(g_depthTexture, g_depthSampler, Input.uv) * g_depthMult;

    if (factor > g_outlineThreshold)
        colour = float4(0, 0, 0, 0); // 1,1,1 also looks okay

    return colour;
}
