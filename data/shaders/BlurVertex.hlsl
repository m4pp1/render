#include "VulkanBindings.hlsl"
#include "VulkanSemantics.hlsl"

VK_BINDING(MaterialDescriptorSetBinding_FirstVertMaterialUniformBuffer + MaterialUniformSlot_Effect, DescriptorSet_Material) cbuffer cbEffect : register(b4)
{
    float2      pixel_size : packoffset(c0);
};

struct VS_INPUT
{
    VK_LOCATION(EVulkanLayout_Position)     float3  pos : POSITION;
    VK_LOCATION(EVulkanLayout_TexCoord0)    float2  uv : TEXCOORD0;
};

struct VS_OUTPUT
{
    float4  pos : SV_POSITION;
    VK_LOCATION(1) float2  uv0 : TEXCOORD0;
    VK_LOCATION(2) float2  uv1 : TEXCOORD1;
    VK_LOCATION(3) float2  uv2 : TEXCOORD2;
    VK_LOCATION(4) float2  uv3 : TEXCOORD3;
    VK_LOCATION(5) float2  uv4 : TEXCOORD4;
    VK_LOCATION(6) float2  uv5 : TEXCOORD5;
    VK_LOCATION(7) float2  uv6 : TEXCOORD6;
};

VS_OUTPUT main(VS_INPUT Input)
{
    VS_OUTPUT output;

    output.pos = float4(Input.pos, 1.0f);

    // by default we step in pixels for the current output
    // higher multipliers will result in larger bloom areas
    float mul = 1.0f;

    output.uv0 = Input.uv - pixel_size * 3.0f * mul;
    output.uv1 = Input.uv - pixel_size * 2.0f * mul;
    output.uv2 = Input.uv - pixel_size * 1.0f * mul;
    output.uv3 = Input.uv;                    
    output.uv4 = Input.uv + pixel_size * 1.0f * mul;
    output.uv5 = Input.uv + pixel_size * 2.0f * mul;
    output.uv6 = Input.uv + pixel_size * 3.0f * mul;

    return output;
}
