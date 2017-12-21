#include "Lighting.hlsl"

#define TRI_PLANAR_TEXTURE_PROJECTION

cbuffer cbData : register(b4)
{
    float       g_forceRockAngle;
    float3      g_mudNoiseTiling;

#ifdef TERRAIN_DYNAMIC_BLENDS // define set from cpp
    float       g_startSand;
    float       g_startGrass;
    float       g_startRock;
    float       g_startSnow;
#endif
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
    float2      uvBase  : TEXCOORD7;
#ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
    float3      posView : TEXCOORD8;
#endif
#ifdef CLIPPING
    float       clip    : SV_ClipDistance0;
#endif
};

Texture2D    g_colourTextureSand : register(t0);
SamplerState g_colourSamplerSand : register(s0);

Texture2D    g_colourTextureGrass : register(t1);
SamplerState g_colourSamplerGrass : register(s1);

Texture2D    g_colourTextureRock : register(t2);
SamplerState g_colourSamplerRock : register(s2);

Texture2D    g_colourTextureSnow : register(t3);
SamplerState g_colourSamplerSnow : register(s3);

Texture2D    g_colourTextureMud : register(t4);
SamplerState g_colourSamplerMud : register(s4);

Texture2D    g_colourTextureNoise : register(t5);
SamplerState g_colourSamplerNoise : register(s5);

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

    Input.normal = normalize(Input.normal);
    Input.normalWorld = normalize(Input.normalWorld);

    #if 1 // texture samples
    float4 colourSand  = TextureSample(g_colourTextureSand,  g_colourSamplerSand,  Input.uv0, Input.normalWorld);
    float4 colourGrass = TextureSample(g_colourTextureGrass, g_colourSamplerGrass, Input.uv1, Input.normalWorld);
    float4 colourRock  = TextureSample(g_colourTextureRock,  g_colourSamplerRock,  Input.uv2, Input.normalWorld);
    float4 colourSnow  = TextureSample(g_colourTextureSnow,  g_colourSamplerSnow,  Input.uv3, Input.normalWorld);
    float4 colourMud   = TextureSample(g_colourTextureMud,   g_colourSamplerMud,   Input.uv4, Input.normalWorld);
    #else // replace textures with flat colours (if we remove 'water', so we have 4 channels, we could store blend/channel in a 4 channel texture)
    float4 colourSand  = float4(1, 1, 0, 1);
    float4 colourGrass = float4(0, 1, 0, 1);
    float4 colourRock  = float4(1, 0, 0, 1);
    float4 colourSnow  = float4(1, 1, 1, 1);
    #endif

#ifdef TERRAIN_DYNAMIC_BLENDS
#else
    float g_startSand = 0.21f;
    float g_startGrass = 0.31f;
    float g_startRock = 0.56f;
    float g_startSnow = 0.875f;
#endif

    float g_widthSand  = (g_startGrass - g_startSand);
    float g_widthGrass = (g_startRock  - g_startGrass);
    float g_widthRock  = (g_startSnow  - g_startRock);

    float g_midSand  = g_startSand  + g_widthSand / 2.0f;
    float g_midGrass = g_startGrass + g_widthGrass / 2.0f;
    float g_midRock  = g_startRock  + g_widthRock / 2.0f;

    float blendSand  = Ramp(Input.height, g_midSand,  g_widthSand);
    float blendGrass = Ramp(Input.height, g_midGrass, g_widthGrass);
    float blendRock  = Ramp(Input.height, g_midRock,  g_widthRock);
    float blendSnow =  Ramp(Input.height, 1.0f,       (1.0f - g_startSnow) * 2.0f);

    float4 colour;

    // mud to grass calculation
    float blendMud = g_colourTextureNoise.Sample(g_colourSamplerNoise, Input.uvBase).r * 1.5f;
    colourGrass = lerp(colourGrass, colourMud, saturate(blendMud));

    // lerp between colours
    if (Input.height < g_startGrass - g_transition)
        colour = colourSand;
    else if (Input.height < g_startRock - g_transition)
        colour = lerp(colourSand, colourGrass, 1.0f - blendSand);
    else if (Input.height < g_startSnow - g_transition)
        colour = lerp(colourGrass, colourRock, 1.0f - blendGrass);
    else
        colour = lerp(colourRock, colourSnow, 1.0f - blendRock);

    // force blend towards rock for non-upright normals (ie. sheer faces)
    float verticality = dot(Input.normalWorld, float3(0, 1, 0));
    float rockBlend = saturate(1.0f - (verticality / g_forceRockAngle));
    colour = lerp(colour, colourRock, rockBlend);

    // finally FORCE snow for high points
    blendSnow = (Input.height - g_startSnow) / (1.0f - g_startSnow);
    blendSnow = max(blendSnow, 0);
    colour = lerp(colour, colourSnow, blendSnow);

#ifdef DEFERRED_LIGHTING
    output.diffuseColour = colour;

    float specular = 0.05f;
    output.specularColour = float4(specular, specular, specular, 1);

    output.normal = PackNormal(Input.normal);
#else
    output.finalColour.rgb = ApplyLighting(
        Input.pos.xyz,
        Input.normal,
        colour.rgb,
        float3(0, 0, 0),
        1);
    output.finalColour.a = colour.a;
#endif

#ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
    output.position = float4(Input.posView, 1);
#endif

    return output;
}
