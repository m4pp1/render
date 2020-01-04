// Crytek style SSAO implemention
//
// sample neighbour pixels depths to look for ones which are in front of ours (which would occlude them)
//
// basic algorithm:
// - for each frame buffer pixel (the ocludee), 
//   - we sample pixels around it at a 'sample radius' (the ocluders) using the depth buffer
//     nb. we reconstruct their position (as it's not available directly in my gbuffer implementation)
//   - for each ocludee/ocluder pair, add to ao contribution based on
//     - angle from ocludee's normal to ocluder pixel: max(0, dot(n,v))
//     - distance to ocludee (closer ones affect it more): * 1.0 / (1.0 + d)
// - since realistically we'd have to sample a lot of neighbour pixels, we instead sample:
//   8 neighbours (4 cardinals, and those rotated 45 degrees, ie. 8 compass directions) at various distances
//   reflected by a random rotation (using a tiled random noise texture)
//
// ref: https://www.gamedev.net/resources/_/technical/graphics-programming-and-theory/a-simple-and-practical-approach-to-ssao-r2753
// this solution improves upon a basic implementation avoiding self-occlusion and haloing
// in this original implementation: http://www.students.science.uu.nl/~3220516/advancedgraphics/papers/ssao_predecessor.pdf
//
// note:
// - normally this would generate a one-channel occlusion buffer which we'll use to subtract from the ambient scene lighting
//   currently i've implemented this as a render pass as that's the easiest way to integrate it as a test
// - it also GLOBALLY subtracts, rather than just affecting the ambient term
// - the above suggests using two passes with different radiuses "one for capturing more global AO and other to bring out small crevices".
//   currently i just use a single pass. on my current model set, reducing the radius didn't help much

#include "VulkanBindings.hlsl"
#include "VulkanSemantics.hlsl"
#include "CommonPixel.hlsl"

// for ease of insertion into our pass system, i'll use an input texture to subtract from
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)  Texture2D    g_colourTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)  SamplerState g_colourSampler : register(s0);

// small tiled texture to provide randomized normals
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)  Texture2D    g_randomTexture : register(t1);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)  SamplerState g_randomSampler : register(s1);

// depth texture, which we'll use to reconstruct position
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 2, DescriptorSet_Material)  Texture2D    g_depthTexture : register(t2);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 2, DescriptorSet_Material)  SamplerState g_depthSampler : register(s2);

// normal texture
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 3, DescriptorSet_Material)  Texture2D    g_normalTexture : register(t3);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 3, DescriptorSet_Material)  SamplerState g_normalSampler : register(s3);

// the constants we'll need, note:
// - occluders: nearby pixels we test
// - ocludee: the pixel we're calculating
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + MaterialUniformSlot_Effect, DescriptorSet_Material) cbuffer cbEffect : register(b4)
{
    float2  g_screenSize;       // display buffer size
    float2  g_randomTextureSize;// our random texture size. we'll use this and screenSize to control tiling of the g_randomTexture
    float   g_scale;            // scales distance between occluders and occludee
    float   g_bias;             // controls the width of the occlusion cone considered by the occludee
    float   g_sampleRadius;     // radius around our ocludee to sample
    float   g_intensity;        // the ao intensity
};

// from DeferredLightingPixel.hlsl (TODO: reuse directly)
struct PSInput
{
    /*location not needed*/                     float4 vPosition    : SV_POSITION;

    VK_LOCATION(EVulkanLayout_TexCoord0)        float2 vUV          : TEXCOORD0;
    VK_LOCATION(EVulkanLayout_TexCoord1)        float3 vViewRay     : TEXCOORD1;
};

// from DeferredLightingPixel.hlsl (TODO: make reusable?)
void GatherDeferredInputs(
    in  PSInput Input,
    out float3 normal,
    out float3 vPositionView)
{
    normal = g_normalTexture.Sample(g_normalSampler, Input.vUV).xyz;
    normal = UnpackNormal(normal);
    normal = normalize(normal);

    // reconstruct position
    float depthNDC = g_depthTexture.Sample(g_depthSampler, Input.vUV).r;
    float linearDepth = GetLinearDepth(depthNDC);

#ifdef WORLD_SPACE_INTER_IN_PS // see vertex shader
    float3 positionVS = Input.vViewRay; // the vViewRay was actually the position
    Input.vViewRay = float3(positionVS.xy / positionVS.z, 1.0f);
#endif

    vPositionView = Input.vViewRay * linearDepth;
}

float2 GetRandom(float2 uv)
{
    return normalize(g_randomTexture.Sample(g_randomSampler, g_screenSize * uv / g_randomTextureSize).xy * 2.0f - 1.0f);
}

// this is a problem, we'd generally use the view ray (interpolated in vertex shader) to sample position.
// however we're sampling from arbitrary uv coordinates, so we need to do some more work to get that.
// one of the comments beneath the article provides ref, hopefully i've just got this right already.
float3 GetPosition(float2 uv)
{
    // convert uv to clip space (-1 to 1)
    float4 clipUV = float4((uv * 2.0f) - 1.0f, 0, 1.0f);

#if 0 // debug
    //return clipUV.xyz;
    return mul(clipUV, g_matInvProjection).xyz;
#else
    // (code from DeferredLightingVertex.hlsl)

    // build a view space position
    float3 positionVS = mul(clipUV, g_mInvProj).xyz;
    // divide by z
    float3 vViewRay = float3(positionVS.xy / positionVS.z, 1.0f);

    // (code from DeferredLightingPixel.hlsl)

    float depthNDC = g_depthTexture.Sample(g_depthSampler, uv).r;
    float linearDepth = GetLinearDepth(depthNDC);

    float3 vPositionView = vViewRay * linearDepth;
    return vPositionView;
#endif
}

float AO(float2 uv, float2 offset, float3 pos, float3 normal)
{
    float3 diff = GetPosition(uv + offset) - pos;
    float3 v = normalize(diff);
    float d = length(diff) * g_scale;
    
    float result = max(0, dot(normal, v) - g_bias);
    result *= (1.0f / (1.0f + d)) * g_intensity; // apply linear attenuation

    return result;
}

struct PSOuput
{
    float4 colour   : SV_TARGET0;
    #ifdef DEBUG_OUTPUT_POS_TEXTURE // optionally defined in cpp
    float4 pos      : SV_TARGET1;
    #endif
};

PSOuput main(PSInput Input)
{
    // untransformed offsets
    const float2 vec[4] =
    {
        float2( 1, 0),
        float2(-1, 0),
        float2( 0, 1),
        float2( 0,-1)
    };

    float3 normal;
    float3 vPositionView;
    GatherDeferredInputs(Input, normal, vPositionView);
    vPositionView = GetPosition(Input.vUV); // fudge: will this work any better? (yes, so something is wrong with the above)

    float2 rand = GetRandom(Input.vUV);

    float ao = 0.0f;
    float rad = g_sampleRadius / vPositionView.z; // removing the divide will lose perspective illusion

    // iterate per vec[]
    int iterations = 4;
    for (int j = 0; j < iterations; ++j)
    {
        // sampling coordinates at 90 degrees
        float2 coord1 = reflect(vec[j], rand) * rad;
        // sampling coordinates rotated by 45 degrees
        float2 coord2 = float2(
            coord1.x * 0.707 - coord1.y * 0.707,
            coord1.x * 0.707 + coord1.y * 0.707);

        // sample at various radiuses, by the two coord offsets
        ao += AO(Input.vUV, coord1 * 0.25, vPositionView, normal);
        ao += AO(Input.vUV, coord2 * 0.50, vPositionView, normal);
        ao += AO(Input.vUV, coord1 * 0.75, vPositionView, normal);
        ao += AO(Input.vUV, coord2 * 1.00, vPositionView, normal);
    }
    ao /= (float)iterations * 4.0;

    PSOuput output;
    output.colour.a = 1.0f;

#if 1
    // weird bit: see comment by g_colourTexture declaration
    float4 colour = g_colourTexture.Sample(g_colourSampler, Input.vUV);
    output.colour.rgb = colour.rgb - ao;
#else
    output.colour = float4(ao, ao, ao, 1.0f);
#endif

    #ifdef DEBUG_OUTPUT_POS_TEXTURE
    output.pos = float4(GetPosition(Input.vUV), 1.0f);
    #endif

    return output;
}
