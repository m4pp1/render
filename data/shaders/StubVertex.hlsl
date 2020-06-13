#include "VulkanSemantics.hlsl"
#include "StubShared.hlsl"

struct VS_INPUT
{
    VK_LOCATION(EVulkanLayout_Position)     float3  pos : POSITION;
    VK_LOCATION(EVulkanLayout_TexCoord0)    float2  uv  : TEXCOORD0;
};

VS_TO_FS main(VS_INPUT Input)
{
    VS_TO_FS output;

    output.pos = float4(Input.pos, 1.0f);
    output.uv = Input.uv;

    return output;
}
