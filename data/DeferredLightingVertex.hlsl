cbuffer cbPerFrame : register(b0)
{
    float4x4    g_matInvProjection      : packoffset(c0);
};

struct VSInput
{
    float2 vPosition    : POSITION;
    //float2 vTexCoord    : TEXCOORD0;
};

struct VSOutput
{
    float4 vPosition    : SV_POSITION;

    float2 vUV          : TEXCOORD0;
    //float2 vView        : TEXCOORD1;
    float3 vViewRay     : TEXCOORD1;
};

void main( VSInput Input, out VSOutput Output)
{
    Output.vPosition = float4(Input.vPosition, 0, 1);
    Output.vPosition.xy *= 2.0f;
    Output.vPosition.xy -= 1.0f;

    // fudge for upside down textures
    Input.vPosition.y = 1 - Input.vPosition.y;

    /*
    Output.vUV       = (Input.vPosition.xy + 1.0f) / 2.0f;
    Output.vView     = Input.vTexCoord;
    */
    Output.vUV = Input.vPosition.xy;

    //
    float3 positionVS = mul(Output.vPosition, g_matInvProjection).xyz;
    Output.vViewRay = float3(positionVS.xy / positionVS.z, 1.0f); // it worked without /z, but iirc we /should/ have a normalise in ps without this
}
