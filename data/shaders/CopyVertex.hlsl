#include "VulkanSemantics.hlsl"
#include "CopyShared.hlsl"

struct VS_INPUT
{
    VK_LOCATION(EVulkanLayout_Position)     float3  pos : POSITION;
#ifdef NO_UV_WRITE
#else
    VK_LOCATION(EVulkanLayout_TexCoord0)    float2  uv  : TEXCOORD0;
#endif
};

VS_TO_FS main(VS_INPUT Input)
{
    VS_TO_FS output;

    output.pos = float4(Input.pos, 1.0f);
#ifdef NO_UV_WRITE
#else
    output.uv = Input.uv;
#endif

    return output;
}
