#include "Lighting.hlsl"

#define TRI_PLANAR_TEXTURE_PROJECTION

cbuffer cbData : register(b4)
{
    float       g_forceRockAngle;
};

static const float g_transition = 0.1f;

struct PixelIn
{
    float4      pos     : SV_POSITION;
    float3      normal  : NORMAL;
    float       height  : TEXCOORD0;
    float3      uv0     : TEXCOORD1;
    float3      uv1     : TEXCOORD2;
    float3      uv2     : TEXCOORD3;
    float3      uv3     : TEXCOORD4;
    float3      uv4     : TEXCOORD5;
    float3      normalWorld : TEXCOORD6;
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

float4 TextureSample(Texture2D tex, SamplerState samp, float3 uv, float3 normal)
{
#ifdef TRI_PLANAR_TEXTURE_PROJECTION
    float3 blendWeights = abs(normal);
    blendWeights = (blendWeights - 0.2f) * 7.0f;
    blendWeights = max(blendWeights, 0);
    blendWeights /= (blendWeights.x + blendWeights.y + blendWeights.z);

    float2 uv1 = uv.xy;
    float2 uv2 = uv.xz;
    float2 uv3 = uv.yz;

    float4 col1 = tex.Sample(samp, uv1);
    float4 col2 = tex.Sample(samp, uv2);
    float4 col3 = tex.Sample(samp, uv3);

    //return float4(blendWeights, 1);
    return 
        col1 * blendWeights.xxxx +
        col2 * blendWeights.yyyy +
        col3 * blendWeights.zzzz;
#else
    return tex.Sample(samp, uv.xz);
#endif
}

PS_OUTPUT main(PixelIn Input)
{
    PS_OUTPUT output;
#if 0
    float4 colour = g_colourTexture.Sample(g_colourSampler, float2(Input.height, 0));
#else

    Input.normal = normalize(Input.normal);
    Input.normalWorld = normalize(Input.normalWorld);

    #if 1 // texture samples
    float4 colour0 = TextureSample(g_colourTexture0, g_colourSampler0, Input.uv0, Input.normalWorld);
    float4 colour1 = TextureSample(g_colourTexture1, g_colourSampler1, Input.uv1, Input.normalWorld);
    float4 colour2 = TextureSample(g_colourTexture2, g_colourSampler2, Input.uv2, Input.normalWorld);
    float4 colour3 = TextureSample(g_colourTexture3, g_colourSampler3, Input.uv3, Input.normalWorld);
    #else // replace textures with flat colours (if we remove 'water', so we have 4 channels, we could store blend/channel in a 4 channel texture)
    float4 colour0 = float4(1, 1, 0, 1);
    float4 colour1 = float4(0, 1, 0, 1);
    float4 colour2 = float4(1, 0, 0, 1);
    float4 colour3 = float4(1, 1, 1, 1);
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

    float sand  = Ramp(Input.height, g_midSand,  g_widthSand);
    float grass = Ramp(Input.height, g_midGrass, g_widthGrass);
    float rock  = Ramp(Input.height, g_midRock,  g_widthRock);
    float snow =  Ramp(Input.height, 1.0f,       (1.0f - g_startSnow) * 2.0f);

    float4 colour;

    #if 0 // simply add colours (this creates bands)
    colour  = colour1 * sand;
    colour += colour2 * grass;
    colour += colour3 * rock;
    colour += colour4 * snow;
    #else // preferable, lerp between colours
    if (Input.height < g_startGrass - g_transition)
        colour = colour0;
    else if (Input.height < g_startRock - g_transition)
        colour = lerp(colour0, colour1, 1.0f - sand);
    else if (Input.height < g_startSnow - g_transition)
        colour = lerp(colour1, colour2, 1.0f - grass);
    else
        colour = lerp(colour2, colour3, 1.0f - rock);
    #endif

    // force blend towards rock for non-upright normals (ie. sheer faces)
    float verticality = dot(Input.normalWorld, float3(0, 1, 0));
    float rockBlend = saturate(1.0f - (verticality / g_forceRockAngle));
    colour = lerp(colour, colour2, rockBlend);

    // finally FORCE snow for high points
    snow = (Input.height - g_startSnow) / (1.0f - g_startSnow);
    snow = max(snow, 0);
    colour = lerp(colour, colour3, snow);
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
