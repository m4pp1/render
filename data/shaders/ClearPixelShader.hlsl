cbuffer cbPerFrame : register(b0)
{
    float4      g_colour;
};

float4 main() : SV_TARGET
{
	return g_colour;
}
