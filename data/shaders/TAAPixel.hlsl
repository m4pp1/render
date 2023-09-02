#include "VulkanSemantics.hlsl"
#include "VulkanBindings.hlsl"
#include "CopyShared.hlsl"
#include "CommonPixel.hlsl"

//#define JITTER_DEBUG_ALHA
#define BLUR_EARLY_OUT
//#define TAA_ALSO_COPY << defined by caller

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   Texture2D           g_currFrameTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   SamplerState        g_currFrameSampler : register(s0);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)   Texture2D           g_prevFrameTexture : register(t1);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)   SamplerState        g_prevFrameSampler : register(s1);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 2, DescriptorSet_Material)   Texture2D           g_velocityTexture : register(t2);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 2, DescriptorSet_Material)   SamplerState        g_velocitySampler : register(s2);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + MaterialUniformSlot_Effect, DescriptorSet_Material) cbuffer cbEffect : register(b4)
{
    float g_blurMaxSpeed;
    float g_jitterMaxDist;
}

void main(
    VS_TO_FS Input,
    out float4 outMain : SV_TARGET0
#ifdef TAA_ALSO_COPY
    , 
    out float4 outCopy : SV_TARGET1
#endif
)
{
    float2 velocity = UnpackVelocity(g_velocityTexture.Sample(g_velocitySampler, Input.uv).xy);
    float2 originalVelocity = velocity;

#ifdef TAA_BLUR
    float4 colour;

    #ifdef BLUR_EARLY_OUT
    if (length(velocity) < 0.001)
    {
        colour = g_currFrameTexture.Sample(g_currFrameSampler, Input.uv);
    }
    else
    #endif
    {
        // PSMotionBlur() in PostProcess.hlsl from https://software.intel.com/en-us/articles/dynamic-resolution-rendering-article
        ///*float2 maxSpeed = float2(g_maxDist, g_maxDist);*/float maxSpeed = g_maxDist;
        float maxSpeed = g_blurMaxSpeed;

        velocity = min(velocity,  maxSpeed);
        velocity = max(velocity, -maxSpeed);

        // NumIterations controls the number of loop iterations and samples we take along the motion blur vector
        uint NumIterations = 11;
        velocity /= NumIterations;

        float2 samplePos = Input.uv;
        colour = float4(0.0f, 0.0f, 0.0f, 0.0f);
        float factor = 1.0f;
        float factorDecay = factor / NumIterations;
        float factorSum = 0.0f;
        [unroll] for (uint i = 0; i < NumIterations; ++i)
        {
            colour += factor * g_currFrameTexture.Sample(g_currFrameSampler, samplePos);
            factorSum += factor;
            samplePos -= velocity;
            factor -= factorDecay;

            //to prevent halo's around disperate velocity parts, we re-sample the velocity the velocity at the new position
            velocity = UnpackVelocity(g_velocityTexture.Sample(g_velocitySampler, samplePos).xy);

            velocity = min(velocity,  maxSpeed);
            velocity = max(velocity, -maxSpeed);
            velocity /= NumIterations;
        }
        colour = colour / factorSum;
    }
#else
    float4 colour = g_currFrameTexture.Sample(g_currFrameSampler, Input.uv);
#endif

#ifdef TAA_JITTER
    // get 1d magnitude
    float dist = length(velocity);
    // clamp at maxDist
    dist = min(dist, g_jitterMaxDist);
    dist /= g_jitterMaxDist;

    // by default we want to alpha 50/50 between samples
    float alpha = 0.5f;
    // then bias it towards 'curr' when we get a lot of motion
    alpha *= (1.0f - dist);

    #ifdef JITTER_DEBUG_ALHA
        //return float4(vel, 0, 1);
        return float4(alpha, alpha, alpha, 0);
    #else // debug render blur alpha
        float4 prev = g_prevFrameTexture.Sample(g_prevFrameSampler, Input.uv);
        float4 curr = colour;

        colour = 
            curr * (1.0f - alpha) +
            prev * alpha;
    #endif
#endif

    //colour = float4(originalVelocity, 0, 0);
    //colour.b = g_blurMaxSpeed;

    outMain = colour;
#ifdef TAA_ALSO_COPY
    outCopy = g_currFrameTexture.Sample(g_currFrameSampler, Input.uv);
#endif
}
