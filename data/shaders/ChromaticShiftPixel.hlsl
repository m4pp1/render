#include "VulkanBindings.hlsl"
#include "VulkanSemantics.hlsl"

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + MaterialUniformSlot_Effect, DescriptorSet_Material) cbuffer cbEffect : register(b4)
{
    float2   scale;
};

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)  Texture2D    g_colourTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)  SamplerState g_colourSampler : register(s0);

struct PS_INPUT
{
    VK_LOCATION(0) float4  pos : SV_POSITION;
    VK_LOCATION(1) float2  uv  : TEXCOORD0;
};

float2 Distort(float2 uv, float amount)
{
    // take uv into range -1..1
    float2 radOffs = (uv * 2.0f) - 1.0f;

    // convert to a vector
    float2 radVec = normalize(radOffs);

    // get length
    float r = length(radOffs);

    // something like r*=r, but we need a 'factor'
    // eg. plot x^(1.5f) https://www.desmos.com/calculator
    // so now values <1 bend in and >1 bend out
    r = pow(r, amount);

    // multiply normalised vector by our new radius
    float2 newVec = radVec * r;

    // convert to uv space
    return (newVec * 0.5f) + 0.5f;
}

float4 main(PS_INPUT Input) : SV_TARGET
{
#if 1
    float2 uvR = Distort(Input.uv, scale.x);
    float2 uvG = Distort(Input.uv, scale.y);
    float2 uvB = uvG;

    float3 colour;

    colour.r = g_colourTexture.Sample(g_colourSampler, uvR).r;
    colour.g = g_colourTexture.Sample(g_colourSampler, uvG).g;
    colour.b = g_colourTexture.Sample(g_colourSampler, uvB).b;

    return float4(colour, 1);
#else
    float2 newUV = Distort(Input.uv, scale.x);
    return g_colourTexture.Sample(g_colourSampler, newUV);
#endif
}
