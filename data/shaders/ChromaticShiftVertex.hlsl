#include "VulkanBindings.hlsl"
#include "VulkanSemantics.hlsl"

VK_BINDING(MaterialDescriptorSetBinding_FirstVertMaterialUniformBuffer + MaterialUniformSlot_Effect, DescriptorSet_Material) cbuffer cbEffect : register(b4)
{
    float2  pixel_size : packoffset(c0);
};

struct VS_INPUT
{
    VK_LOCATION(EVulkanLayout_Position)     float3  pos : POSITION;
    VK_LOCATION(EVulkanLayout_TexCoord0)    float2  uv : TEXCOORD0;
};

struct VS_OUTPUT
{
    VK_LOCATION(0) float4  pos : SV_POSITION;
    VK_LOCATION(1) float2  uv  : TEXCOORD0;
};

VS_OUTPUT main(VS_INPUT Input)
{
    VS_OUTPUT output;

    output.pos = float4(Input.pos, 1.0f);

    output.uv = Input.uv;

    return output;
}
