Texture2D    g_colourTexture : register(t0);
SamplerState g_colourSampler : register(s0);

struct PS_INPUT
{
    float4  pos : SV_POSITION;
    float2  uv0 : TEXCOORD0;
    float2  uv1 : TEXCOORD1;
    float2  uv2 : TEXCOORD2;
    float2  uv3 : TEXCOORD3;
    float2  uv4 : TEXCOORD4;
    float2  uv5 : TEXCOORD5;
    float2  uv6 : TEXCOORD6;
};

float4 main(PS_INPUT Input) : SV_TARGET
{
    float4 output = float4(0, 0, 0, 1);
    float3 colour;
    
    float mul = 0.6f;

#if 1
    // nb. dot() gets the magnitude
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv0).rgb; output.rgb += dot(colour, colour);
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv1).rgb; output.rgb += dot(colour, colour);
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv2).rgb; output.rgb += dot(colour, colour);
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv3).rgb; output.rgb += dot(colour, colour);
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv4).rgb; output.rgb += dot(colour, colour);
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv5).rgb; output.rgb += dot(colour, colour);
    colour = g_colourTexture.Sample(g_colourSampler, Input.uv6).rgb; output.rgb += dot(colour, colour);

    output *= 1.0f / 7.0f;

    //output.r = g_colourTexture.Sample(g_colourSampler, Input.uv3).r; // debug (but makes interesting artifacts)

    output *= mul;

#else
    output = g_colourTexture.Sample(g_colourSampler, Input.uv3);
#endif

    return output;
}
