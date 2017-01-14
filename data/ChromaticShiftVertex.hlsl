cbuffer cbEffect : register(b4)
{
    float2  pixel_size : packoffset(c0);
};

struct VS_INPUT
{
    float3  pos : POSITION;
    float2  uv : TEXCOORD0;
};

struct VS_OUTPUT
{
    float4  pos : SV_POSITION;
    float2  uv  : TEXCOORD0;
};

VS_OUTPUT main(VS_INPUT Input)
{
    VS_OUTPUT output;

    output.pos = float4(Input.pos, 1.0f);

    output.uv = Input.uv;

    return output;
}
