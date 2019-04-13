#include "VulkanBindings.hlsl"
#include "VulkanSemantics.hlsl"

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)  Texture2D    g_colourTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)  SamplerState g_colourSampler : register(s0);

#ifdef DYNAMIC_EXPOSURE
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)  Texture2D    g_downscaleTexture : register(t1);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)  SamplerState g_downscaleSampler : register(s1);
#endif

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + MaterialUniformSlot_Effect, DescriptorSet_Material) cbuffer cbEffect : register(b4)
{
    float   MaxLum;
    float   LumContrib;
    float   A, B, C, D, E, F;
    float   ExposureBias;
    float   W;
};

struct PS_INPUT
{
    VK_LOCATION(0) float4  pos : SV_POSITION;
    VK_LOCATION(1) float2  uv  : TEXCOORD0;
};

#ifdef DYNAMIC_EXPOSURE
static const float3 LUM_CONVERT = float3(0.299f, 0.587f, 0.114f);

float GetLuminance()
{
    float3 colour = g_downscaleTexture.Sample(g_downscaleSampler, float2(0.5f, 0.5f)).rgb;
    float lum = dot(colour, LUM_CONVERT);

    return lum / MaxLum;
}
#endif

float3 ToneMap(float3 x)
{
    float3 y = ((x*(A*x + C*B) + D*E) / (x*(A*x + B) + D*F)) - E / F;
    return y;//pow(y, 1.0f / 2.2f); << pow() will be done by SRGB_PRESENT
}

float3 ToneMapExposeAndWhiteBalance(float3 colour)
{
    colour.rgb = ToneMap(colour.rgb);

    // exposure control
#ifdef DYNAMIC_EXPOSURE
    float luminance = min(1.0f, GetLuminance());

    luminance = (luminance * LumContrib) + (1.0f - LumContrib);

    colour.rgb *= luminance;
#endif

    colour.rgb *= ExposureBias;

    // hable's logic
    float3 whiteScale = 1.0f / ToneMap(W);
    colour.rgb *= whiteScale;

    return colour;
}

float4 main(PS_INPUT Input) : SV_TARGET0
{
    float4 output;

#ifdef TONEMAP_DEBUG
    float2 uv = Input.uv;

    float scale = 3.0f; // graph range: 0..n
    uv *= float2(scale, scale);

    float powx = pow(uv.x, 2.2f); 

    float debugTone = ToneMapExposeAndWhiteBalance(float3(powx, powx, powx)).x; // get tonemap value for this x
    float debugOut  = ((scale - uv.y) < debugTone) ? 1 : 0; // set white if below for this y

    output = float4(debugOut, debugOut, debugOut, debugOut);

    //
    float bg = 0;

    // draw markers every 1.0
    float thresh = 0.05f;
    if (debugOut == 0)
    {
        if (frac(uv.x) < thresh || frac(uv.x) > 1.0f - thresh ||
            frac(uv.y) < thresh || frac(uv.y) > 1.0f - thresh)
        {
            bg = 1.0f;
        }
    }

    // draw
    output = (debugOut > 0) ? float4(debugOut, debugOut, debugOut, 1) : float4(bg, 0, 0, 1);
    output.rgb *= 0.2f;
#else
    float4 colour = g_colourTexture.Sample(g_colourSampler, Input.uv);
    output = float4(ToneMapExposeAndWhiteBalance(colour.rgb), 1);
#endif

    return output;
}
