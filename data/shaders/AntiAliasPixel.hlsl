// pretty literal copy from http://gamedevs.org/uploads/deferred-shading-tutorial.pdf
// looks for normal discontinuities (so, edges), the larger the discontinuity the larger the area we'll sample for the blur

#include "VulkanBindings.hlsl"
#include "VulkanSemantics.hlsl"
#include "CommonPixel.hlsl"

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)  Texture2D    g_colourTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)  SamplerState g_colourSampler : register(s0);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)  Texture2D    g_normalTexture : register(t1);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)  SamplerState g_normalSampler : register(s1);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + MaterialUniformSlot_Effect, DescriptorSet_Material) cbuffer cbEffect : register(b4)
{
    float2  pixel_size;
    float   extra_blur;
};

struct PS_INPUT
{
    /*location not needed*/                     float4 vPosition    : SV_POSITION;
    VK_LOCATION(EVulkanLayout_TexCoord0)        float2 vUV          : TEXCOORD0;
    VK_LOCATION(EVulkanLayout_TexCoord1)        float3 vViewRay     : TEXCOORD1;
};

float4 main(PS_INPUT Input) : SV_TARGET
{
    const float2 delta[8] = 
    {
        float2(-1,1),float2(1,-1),float2(-1,1),float2(1,1),
        float2(-1,0),float2(1,0),float2(0,-1),float2(0,1)
    };

    // sample centre
    float3 centre = UnpackNormal(g_normalTexture.Sample(g_normalSampler, Input.vUV).xyz);
    float factor = 0;

    // sample 4 neighbours (these could be non-dependant reads)
    int i;
    for (i = 0; i < 4; i++)
    {
        // tbh UnpackNormal() does't have much effect, but is more correct
        float3 t = UnpackNormal(g_normalTexture.Sample(g_normalSampler, Input.vUV + delta[i] * pixel_size).xyz);
        t -= centre;
        factor += dot(t, t);
    }

    // add on a default amount of blurring for general softening
    factor += extra_blur;

    // accumulator
    float4 colour = float4(0, 0, 0, 0);

    // sample 8 neighbours (dependant reads), offset weighted by 'factor'
    for (i = 0; i < 8; i++)
    {
        colour += g_colourTexture.Sample(g_colourSampler, Input.vUV + delta[i] * pixel_size * factor);
    }

    // add on double centre
    colour += 2.0f * g_colourTexture.Sample(g_colourSampler, Input.vUV);

    // and down to an average
    colour *= 1.0f / 10.0f;

    // DEBUG
    //colour = float4(factor, factor, factor, 1.0f);

	return colour;
}
