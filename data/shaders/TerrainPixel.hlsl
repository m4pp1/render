#include "Lighting.hlsl"

static const float g_transition = 0.1f;

struct PixelIn
{
    float4      pos     : SV_POSITION;
    float3      normal  : NORMAL;
    float       height  : TEXCOORD0;
    float2      uv0     : TEXCOORD1;
    float2      uv1     : TEXCOORD2;
    float2      uv2     : TEXCOORD3;
    float2      uv3     : TEXCOORD4;
    float2      uv4     : TEXCOORD5;
};

#if 0
Texture2D    g_colourTexture : register(t0);
SamplerState g_colourSampler : register(s0);
#else
Texture2D    g_colourTexture0 : register(t0);
SamplerState g_colourSampler0 : register(s0);

Texture2D    g_colourTexture1 : register(t1);
SamplerState g_colourSampler1 : register(s1);

Texture2D    g_colourTexture2 : register(t2);
SamplerState g_colourSampler2 : register(s2);

Texture2D    g_colourTexture3 : register(t3);
SamplerState g_colourSampler3 : register(s3);

Texture2D    g_colourTexture4 : register(t4);
SamplerState g_colourSampler4 : register(s4);
#endif

struct PS_OUTPUT
{
#ifdef DEFERRED_LIGHTING
    float4 diffuseColour    : SV_TARGET0;
    float4 specularColour   : SV_TARGET1;
    float4 normal           : SV_TARGET2;

#ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
    float4 position         : SV_TARGET3;
#endif

#else
    float4 finalColour      : SV_TARGET;
#endif
};

float Ramp(float x, float mid, float width)
{
    float a = 1.0f - (abs(x - mid) / g_transition);
    float b = a + ((width * 0.5f) / g_transition);
    return max(0.0f, min(1.0f, b));
}

PS_OUTPUT main(PixelIn Input)
{
    PS_OUTPUT output;
#if 0
    float4 colour = g_colourTexture.Sample(g_colourSampler, float2(Input.height, 0));
#else

    #if 1 // texture samples
    float4 colour0 = g_colourTexture0.Sample(g_colourSampler0, Input.uv0);
    float4 colour1 = g_colourTexture1.Sample(g_colourSampler1, Input.uv1);
    float4 colour2 = g_colourTexture2.Sample(g_colourSampler2, Input.uv2);
    float4 colour3 = g_colourTexture3.Sample(g_colourSampler3, Input.uv3);
    float4 colour4 = g_colourTexture4.Sample(g_colourSampler4, Input.uv4);
    #else // replace textures with flat colours (if we remove 'water', so we have 4 channels, we could store blend/channel in a 4 channel texture)
    float4 colour0 = float4(0, 0, 1, 1);
    float4 colour1 = float4(1, 1, 0, 1);
    float4 colour2 = float4(0, 1, 0, 1);
    float4 colour3 = float4(1, 0, 0, 1);
    float4 colour4 = float4(1, 1, 1, 1);
    #endif

    float g_startSand = 0.21f;
    float g_startGrass = 0.31f;
    float g_startRock = 0.56f;
    float g_startSnow = 0.875f;

    float g_widthSand  = (g_startGrass - g_startSand);
    float g_widthGrass = (g_startRock  - g_startGrass);
    float g_widthRock  = (g_startSnow  - g_startRock);

    float g_midSand  = g_startSand  + g_widthSand / 2.0f;
    float g_midGrass = g_startGrass + g_widthGrass / 2.0f;
    float g_midRock  = g_startRock  + g_widthRock / 2.0f;

    float water = Ramp(Input.height, 0.0f,       g_startSand * 2.0f);
    float sand  = Ramp(Input.height, g_midSand,  g_widthSand);
    float grass = Ramp(Input.height, g_midGrass, g_widthGrass);
    float rock  = Ramp(Input.height, g_midRock,  g_widthRock);
    float snow =  Ramp(Input.height, 1.0f,       (1.0f - g_startSnow) * 2.0f);

    float4 colour;

    #if 0 // simply add colours (this creates bands)
    colour  = colour0 * water;
    colour += colour1 * sand;
    colour += colour2 * grass;
    colour += colour3 * rock;
    colour += colour4 * snow;
    #else // preferable, lerp between colours
    if (Input.height < g_startSand - g_transition)
        colour = colour0;
    else if (Input.height < g_startGrass - g_transition)
        colour = lerp(colour0, colour1, 1.0f - water);
    else if (Input.height < g_startRock - g_transition)
        colour = lerp(colour1, colour2, 1.0f - sand);
    else if (Input.height < g_startSnow - g_transition)
        colour = lerp(colour2, colour3, 1.0f - grass);
    else
        colour = lerp(colour3, colour4, 1.0f - rock);
    #endif

#endif

#ifdef DEFERRED_LIGHTING
    output.diffuseColour = colour;

    float specular = 0.05f;
    output.specularColour = float4(specular, specular, specular, 1);

    output.normal = PackNormal(Input.normal);
#else
    output.finalColour = colour;
#endif

    return output;
}
