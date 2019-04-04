#include "VulkanSemantics.hlsl"
#include "VulkanBindings.hlsl"

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + MaterialUniformSlot_Effect, DescriptorSet_Material) cbuffer cbEffect : register(b4)
{
    // dummy
}

struct PS_INPUT
{
    VK_LOCATION(0) float4  pos : SV_POSITION;
    VK_LOCATION(1) float2  uv  : TEXCOORD0;
};

float4 main(PS_INPUT Input) : SV_TARGET
{
    return float4(0,0,0,0);
}
