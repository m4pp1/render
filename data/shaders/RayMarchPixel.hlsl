// from my https://www.shadertoy.com/view/fsXyWH
// which was from https://viclw17.github.io/2018/11/29/raymarching-algorithm

#undef USE_SHADOWS // current camera not suitable

#include "CommonPixel.hlsl"
#include "Lighting.hlsl"
#include "RayMarchShared.hlsl"
#include "noise.hlsl"

#define USE_TEXTURE
//#define USE_INIGO_NOISE
//#define USE_VALUE_NOISE

#define USE_CBUFFER_SCALES // useful, but seems to cause some glitching (also slowdown)

VK_BINDING(MaterialDescriptorSet_DiffuseTexture, DescriptorSet_Material) Texture2D    g_diffuseTexture : register(t0);
VK_BINDING(MaterialDescriptorSet_DiffuseTexture, DescriptorSet_Material) SamplerState g_diffuseSampler : register(s0);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + 4, DescriptorSet_Material) cbuffer cbData : register(b4)
{
    matrix  g_viewMatrix;
    
    float3  g_eyePos;
    float   g_padding;

#ifdef USE_CBUFFER_SCALES
    float   uvScale;
    float   sampleZ;
    float   g_padding2, g_padding3;
#endif
};

static const float FLT_MAX = 100000.0f;

static const int TerrainInterpolate = 1;
#ifdef USE_TEXTURE
static const int TerrainProportionalError = 0; // causes problems for texture terrain in distance
#else
static const int TerrainProportionalError = 1;
#endif

#ifdef USE_TEXTURE
static const float GlobalScale = 0.04f;
#else
static const float GlobalScale = 1.0f;
#endif

#ifndef USE_CBUFFER_SCALES
static const float uvScale = 1.0f;
static const float sampleZ = 0;
#endif

static const float heightScale = 0.8f;

static const float TerrainClipNear = 0.01f;
static const float TerrainClipFar = 10.0f;
static const float TerrainStep = 0.0025f; // increase this for speedups, will cause problems towards TerrainClipFar though

#ifdef USE_INIGO_NOISE
// https://iquilezles.org/articles/morenoise/
// discusses noise functions returning derivitives (which we can use as normals).
// myRandomMagic() is the hashing function, taken from https://www.shadertoy.com/view/XsXfRH

float hash(float3 p)  // replace this by something better
{
    p = 50.0 * frac(p * 0.3183099 + float3(0.71, 0.113, 0.419));
    return -1.0 + 2.0 * frac(p.x * p.y * p.z * (p.x + p.y + p.z));
}

// return value noise (in x) and its derivatives (in yzw)
float4 noised(in float3 x)
{
    float3 i = floor(x);
    float3 w = frac(x);

    #if 1
    // quintic interpolation
    float3 u = w * w * w * (w * (w * 6.0 - 15.0) + 10.0);
    float3 du = 30.0 * w * w * (w * (w - 2.0) + 1.0);
    #else
    // cubic interpolation
    float3 u = w * w * (3.0 - 2.0 * w);
    float3 du = 6.0 * w * (1.0 - w);
    #endif    


    float a = hash(i + float3(0.0, 0.0, 0.0));
    float b = hash(i + float3(1.0, 0.0, 0.0));
    float c = hash(i + float3(0.0, 1.0, 0.0));
    float d = hash(i + float3(1.0, 1.0, 0.0));
    float e = hash(i + float3(0.0, 0.0, 1.0));
    float f = hash(i + float3(1.0, 0.0, 1.0));
    float g = hash(i + float3(0.0, 1.0, 1.0));
    float h = hash(i + float3(1.0, 1.0, 1.0));

    float k0 = a;
    float k1 = b - a;
    float k2 = c - a;
    float k3 = e - a;
    float k4 = a - b - c + d;
    float k5 = a - c - e + g;
    float k6 = a - b - e + f;
    float k7 = -a + b + c - d + e - f - g + h;

    return float4(k0 + k1 * u.x + k2 * u.y + k3 * u.z + k4 * u.x * u.y + k5 * u.y * u.z + k6 * u.z * u.x + k7 * u.x * u.y * u.z,
        du * float3(k1 + k4 * u.y + k6 * u.z + k7 * u.y * u.z,
            k2 + k5 * u.z + k4 * u.x + k7 * u.z * u.x,
            k3 + k6 * u.x + k5 * u.y + k7 * u.x * u.y));
}

//#define _NOISE // normal generation doens't use same function, so will be inconsistent

#ifdef _NOISE
float _hash1(float n)
{
    return frac(n * 17.0 * frac(n * 0.3183099));
}
float _noise(in float3 x)
{
    float3 p = floor(x);
    float3 w = frac(x);

#if 1
    float3 u = w * w * w * (w * (w * 6.0 - 15.0) + 10.0);
#else
    float3 u = w * w * (3.0 - 2.0 * w);
#endif

    float n = p.x + 317.0 * p.y + 157.0 * p.z;

    float a = _hash1(n + 0.0);
    float b = _hash1(n + 1.0);
    float c = _hash1(n + 317.0);
    float d = _hash1(n + 318.0);
    float e = _hash1(n + 157.0);
    float f = _hash1(n + 158.0);
    float g = _hash1(n + 474.0);
    float h = _hash1(n + 475.0);

    float k0 = a;
    float k1 = b - a;
    float k2 = c - a;
    float k3 = e - a;
    float k4 = a - b - c + d;
    float k5 = a - c - e + g;
    float k6 = a - b - e + f;
    float k7 = -a + b + c - d + e - f - g + h;

    return -1.0 + 2.0 * (k0 + k1 * u.x + k2 * u.y + k3 * u.z + k4 * u.x * u.y + k5 * u.y * u.z + k6 * u.z * u.x + k7 * u.x * u.y * u.z);
}
#endif

// second section of https://iquilezles.org/articles/morenoise/
// fraction brownian noise
static const float3x3 m3 = float3x3(
    0.00, 0.80, 0.60,
    -0.80, 0.36, -0.48,
    -0.60, -0.48, 0.64);
static const float3x3 m3i = float3x3(
    0.00, -0.80, -0.60,
    0.80, 0.36, -0.48,
    0.60, -0.48, 0.64);

float fbm_4(in float3 x)
{
    float f = 2.0;
    float s = 0.5;
    float a = 0.0;
    float b = 0.5;
    for (int i = 0; i < 4; i++)
    {
#ifdef _NOISE
        float n = _noise(x);
#else
        float n = noised(x);
#endif
        a += b * n;
        b *= s;
        x = mul(float3(f,f,f), m3) * x; // mul() result interesting both ways round
    }
    return a;
}

float4 uvScaledNoise(in float2 uv)
{
    //return noised(float3(uv, sampleZ));
    return fbm_4(float3(uv, sampleZ));
}
#endif

float t(float2 uv)
{
#ifdef USE_INIGO_NOISE
    return uvScaledNoise(uv).x;
#elif defined(USE_VALUE_NOISE)
    return cnoise(float3(uv, sampleZ));
#elif defined(USE_TEXTURE)
    
    #if 0 
    // rounding to the texture resolution reduces error, 
    // but we still have inconsitencies due to the accuracy of terrain stepping when the camera is not aligned to the grid
    float rounding = 1024.0f * 8.0f;
    uv = floor(uv * rounding) / rounding;
    #endif

    return g_diffuseTexture.SampleLevel(g_diffuseSampler, uv, 0).g;
#else
    #error no terrain function selected
#endif
}

bool heightField(float3 pos3d, out float height)
{
    const bool uvClamp = false;

    // worldspace xz is uv
    float2 uv = pos3d.xz * uvScale * GlobalScale;

    // discard samples outside texture
    //if (uvClamp)
    //{
    //    float2 satUV = clamp(uv, float2(0, 0), float2(1, 1));
    //    if (satUV != uv)
    //        return false;
    //}

    // sample height at that position
    height = t(uv);// *heightScale;

    // return relative value
    return pos3d.y < height;
}

float marchTerrainDist(float3 start, float3 dir)
{
    float3 p = start;
    float dTotal = TerrainClipNear;
    float dStep = TerrainStep;
    float defaultDStep = dStep;

    float lastHeight = 0.0f, lastPY = 0.0f;

    for (float t = TerrainClipNear; t < TerrainClipFar; t += dStep)
    {
        float height;
        bool hit = heightField(p, height);
        if (hit)
        {
            if (TerrainInterpolate != 0)
            {
                // inigo: interpolate the intersection distance
                return dTotal - dStep + dStep *
                    (lastHeight - lastPY) /
                    (p.y - lastPY - height + lastHeight);
            }
            else
            {
                return dTotal + dStep * 0.5;
            }
        }

        // inigo: allow the error to be proportional to the distance
        if (TerrainProportionalError != 0) 
            dStep = defaultDStep * t;

        lastHeight = height;
        lastPY = p.y;

        p += dir * dStep;
        dTotal += dStep;
    }

    return FLT_MAX;
}

float3 getTerrainNormal(float2 hitUV)
{
#if defined(USE_INIGO_NOISE) && 1
    float4 noise = uvScaledNoise(hitUV);
    return noise.yzw; // nb. normaliing this created weird artifacts
#else
    float onePixel = 1.0f / 1024.0f; // was 0.01f
    float3 smol = float3(onePixel, onePixel, 0);
    float increaseToMakeTerrainLightingMoreSubtle = 32.0f;
    
    float3 n;
    n.x = t(hitUV + smol.xy) - t(hitUV - smol.xy);
    n.y = increaseToMakeTerrainLightingMoreSubtle * smol.x;
    n.z = t(hitUV + smol.yx) - t(hitUV - smol.yx);

    return normalize(n);
#endif
}

float planeIntersect(float3 start, float3 dir)
{
    float epsilon = 0.001f;
    float terrainHeight = 0.1f;

    float3 normal = float3(0, 1, 0);
    float3 center = float3(0, terrainHeight, 0);

    float denom = dot(normal, dir);
    if (abs(denom) > epsilon)
    {
        float3 diff = center - start;
        float t = dot(diff, normal) / denom;

        if (t >= epsilon)
            return true;
    }

    return false;
}

float4 marchTerrain(float3 start, float3 dir, out float d)
{
    if (!planeIntersect(start, dir))
        return float4(1, 0, 0, 1);

    d = marchTerrainDist(start, dir);
    if (d < FLT_MAX)
    {
        float2 hitUV = (start.xz + (dir.xz * d)) * uvScale * GlobalScale;
#if 1
        float3 normalWorld = getTerrainNormal(hitUV);
        float3 normalView = mul(float4(normalWorld, 0), g_viewMatrix).xyz;

        float3 specularColour = float3(1, 1, 1);
        float specularPower = 1.0f;
        float3 hitPosWorld = start + dir * d;
        float3 hitPosView = mul(float4(hitPosWorld,1), g_viewMatrix).xyz;

        #if 1
        float3 colour = ApplyLighting(
            g_lighting,
            hitPosView,
            normalView,
            float3(1,1,1),
            specularColour,
            specularPower);
        #else // shim in some lighting, can't immediately see why above isn't working
        float3 light = float3(0.5, 0, 1);
        float lum = dot(light, /*normalView*/normalWorld);
        lum = max(lum, 0.2f);
        float3 colour = lum * float3(1, 0, 0);
        #endif

        //return float4(hitPosView, 1);
        //return float4(normalView, 1);
        return float4(colour, 1);
#else
        return float4(hitUV, 0, 1);
#endif
    }
    return float4(0, 0, 0, 0);
}

void main(VS_TO_FS Input, out PS_OUTPUT Output)
{
    float4 colour = float4(1, 0, 0, 1);

    float3 start = g_eyePos;
    float3 dir = normalize(Input.vPositionWorld - start);

#if 0
    float dist = marchTerrainDist(start, dir);
    if (dist < FLT_MAX)
        colour = float4(dist, 0, 0, 1);
    else
        colour = float4(0, 0, 0, 0);
#else
    float distTerrain;
    colour = marchTerrain(start, dir, distTerrain);

    if (distTerrain < FLT_MAX)
    {
        float fade = (TerrainClipFar - distTerrain) / TerrainClipFar;
        colour *= pow(abs(fade), 0.8);
    }
#endif

    //colour.rg = dir;

#ifdef DEFERRED_LIGHTING
    // clearly this isn't proper implementation, i just want this to not craash in deferred
    float3 vNormal = float3(0, 0, 1);
    Output.diffuseColour = float4(1, 1, 1, 1);
    Output.specularColour = float4(0, 0, 0, PackSpecPower(1));
    Output.normal = PackNormal(vNormal);
#else
    Output.finalColour = colour;
#endif
}
