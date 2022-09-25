#include "CommonPixel.hlsl"
#include "Lighting.hlsl"
#include "GenericShared.hlsl"
#include "PushConstants.hlsl"
#include "noise.hlsl"

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + MaterialUniformSlot_Default, DescriptorSet_Material) cbuffer cbPerObjectMaterial : register(b2)
{
    // unused, but required
}

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + 4, DescriptorSet_Material) cbuffer cbData : register(b4)
{
    float3              m_skyHiColour;
    float               m_maxSkyLum;
    float3              m_skyLoColour;
    float               m_maxCloudLum;

    float               m_tiling;
    float               m_time;
    float               m_wTimeScale;
    float               m_wTimePeriod;

    float2              m_uvTimeScale;
    float               m_horizonHigh;
    float               m_horizonLow;
}

float sampleClouds(float2 uv)
{
    uv += (m_uvTimeScale * m_time * 0.1f);

    float3 tiling = float3(m_tiling, m_tiling, m_wTimePeriod);
    float lum = pnoise(float3(uv, (m_time * m_wTimeScale) / m_wTimePeriod) * tiling, tiling);

    lum = max(lum * m_maxCloudLum, 0);

    return lum;
}

void main(VS_TO_FS Input, out PS_OUTPUT Output)
{
    float4 colour = float4(1, 1, 1, 1);

//#ifdef DIFFUSE_TEXTURE
//    colour = g_diffuseTexture.Sample(g_diffuseSampler, DIFFUSE_TEXTURE_TEXCOORD);
//#endif

#ifdef HAS_UV_CHANNEL_0
    float height = (1.0f - Input.vTexCoord0.y);
    height = (height - m_horizonLow) / (m_horizonHigh - m_horizonLow);
    height += m_horizonLow;
    height = clamp(height, 0, 1);

    float cloudLum = sampleClouds(Input.vTexCoord0);
    cloudLum *= height;

    float skyV = abs((Input.vTexCoord0.y - 0.5f) * 2.0f);
    colour = cloudLum + float4(lerp(m_skyLoColour, m_skyHiColour, skyV) * m_maxSkyLum, 1);
#endif

#ifdef DEFERRED_LIGHTING
    Output.diffuseColour = colour;
    Output.specularColour = float4(0, 0, 0, PackSpecPower(1));
    Output.normal = PackNormal(Input.vNormal);

    #if defined(DEFERRED_LIGHTING_DEBUG_POS_BUFFER) && defined(LIGHTING)
    Output.position = float4(Input.vPositionView, 1);
    #endif
#elif defined(NO_COLOUR_WRITES)
#else
    Output.finalColour = colour;
#endif

#ifdef VELOCITY
    Output.velocity = PackVelocity(
        Input.vCurrPos.xy / Input.vCurrPos.w -
        Input.vLastPos.xy / Input.vLastPos.w);
#endif
}
