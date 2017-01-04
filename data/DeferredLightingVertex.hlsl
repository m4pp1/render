cbuffer cbPerFrame : register(b0)
{
    float4x4    g_matInvProjection      : packoffset(c0);
};

struct VSInput
{
    float2 vPosition    : POSITION;
    float2 vTexCoord    : TEXCOORD0;
};

struct VSOutput
{
    float4 vPosition    : SV_POSITION;

    float2 vUV          : TEXCOORD0;
    float3 vViewRay     : TEXCOORD1;
};

void main( VSInput Input, out VSOutput Output)
{
    Output.vPosition = float4(Input.vPosition, 0, 1);

    Output.vUV = Input.vTexCoord;

    float3 positionVS = mul(Output.vPosition, g_matInvProjection).xyz;
    Output.vViewRay = float3(positionVS.xy / positionVS.z, 1.0f); // it worked without /z, but iirc we /should/ have a normalise in ps without this
}
