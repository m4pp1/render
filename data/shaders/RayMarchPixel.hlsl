// from my https://www.shadertoy.com/view/fsXyWH
// which was from https://viclw17.github.io/2018/11/29/raymarching-algorithm

#undef USE_SHADOWS // current camera not suitable

#include "CommonPixel.hlsl"
#include "Lighting.hlsl"
#include "RayMarchShared.hlsl"
#include "noise.hlsl"

//#define USE_VALUE_NOISE

VK_BINDING(MaterialDescriptorSet_DiffuseTexture, DescriptorSet_Material) Texture2D    g_diffuseTexture : register(t0);
VK_BINDING(MaterialDescriptorSet_DiffuseTexture, DescriptorSet_Material) SamplerState g_diffuseSampler : register(s0);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + 4, DescriptorSet_Material) cbuffer cbData : register(b4)
{
    matrix  g_viewMatrix;
    float3  g_eyePos;
    float   g_padding;
};

static const float FLT_MAX = 100000.0f;

static const int TerrainInterpolate = 1;
static const int TerrainProportionalError = 1;

static const float uvScale = 0.04f;
static const float heightScale = 0.8f;

static const float TerrainClipNear = 0.01f;
static const float TerrainClipFar = 10.0f;

float t(float2 uv)
{
#ifdef USE_VALUE_NOISE
    return cnoise(float3(uv / uvScale, 0));
#else
    return g_diffuseTexture.SampleLevel(g_diffuseSampler, uv, 0).g;
#endif
}

bool heightField(float3 pos3d, out float height)
{
    const bool uvClamp = false;

    // worldspace xz is uv
    float2 uv = pos3d.xz * uvScale;

    // discard samples outside texture
    //if (uvClamp)
    //{
    //    float2 satUV = clamp(uv, float2(0, 0), float2(1, 1));
    //    if (satUV != uv)
    //        return false;
    //}

    // sample height at that position
    height = t(uv) * heightScale;

    // return relative value
    return pos3d.y < height;
}

float marchTerrainDist(float3 start, float3 dir)
{
    float3 p = start;
    float dTotal = TerrainClipNear;
    float dStep = 0.01f;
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
    float onePixel = 1.0f / 1024.0f; // was 0.01f
    float3 smol = float3(onePixel, onePixel, 0);
    float increaseToMakeTerrainLightingMoreSubtle = 32.0f;
    
    float3 n;
    n.x = t(hitUV + smol.xy) - t(hitUV - smol.xy);
    n.y = increaseToMakeTerrainLightingMoreSubtle * smol.x;
    n.z = t(hitUV + smol.yx) - t(hitUV - smol.yx);

    return normalize(n);
}

float4 marchTerrain(float3 start, float3 dir, out float d)
{
    d = marchTerrainDist(start, dir);
    if (d < FLT_MAX)
    {
        float2 hitUV = (start.xz + (dir.xz * d)) * uvScale;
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
        colour *= pow(fade, 0.8);
    }
#endif

    //colour.rg = dir;

    // only works in forward rendering
    Output.finalColour = colour;
}
