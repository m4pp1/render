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
    float2  uvR : TEXCOORD0;
    float2  uvG : TEXCOORD1;
    float2  uvB : TEXCOORD2;
};

VS_OUTPUT main(VS_INPUT Input)
{
    VS_OUTPUT output;

    output.pos = float4(Input.pos, 1.0f);

    output.uvR = Input.uv + float2(pixel_size.x * 3.0f, 0);
    output.uvG = Input.uv;
    output.uvB = Input.uv +float2(0, pixel_size.y * 2.0f);

    return output;
}
