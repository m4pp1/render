#include "VulkanSemantics.hlsl"
#include "GodRaysBuildOcclusionShared.hlsl"

struct VS_INPUT
{
    VK_LOCATION(EVulkanLayout_Position)     float3  pos : POSITION;
    VK_LOCATION(EVulkanLayout_TexCoord0)    float2  uv  : TEXCOORD0;
};

VS_TO_FS main(VS_INPUT Input)
{
    VS_TO_FS output;

    output.pos = float4(Input.pos, 1.0f);
    output.uvGlow = Input.uv;

    float2 screen = Input.pos.xy;
    screen.y = -screen.y;
    screen *= float2(0.5f, 0.5f);
    screen += float2(0.5f, 0.5f);
    output.uvScreen = screen;

    return output;
}
