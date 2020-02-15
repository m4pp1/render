#include "CommonPixel.hlsl"
#include "Lighting.hlsl"
#include "GenericShared.hlsl"
#include "PushConstants.hlsl"

//--------------------------------------------------------------------------------------
// Globals
//--------------------------------------------------------------------------------------
#ifdef YAY_VULKAN
#else
cbuffer cbPerObjectGeneric : register(b1)
{
    float   g_fade;
};
#endif

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + MaterialUniformSlot_Default, DescriptorSet_Material) cbuffer cbPerObjectMaterial : register(b2)
{
    float4  g_vAmbientColour        : packoffset(c0);
    float4  g_vDiffuseColour        : packoffset(c1);

    float3  g_vMatSpecularColour    : packoffset(c2);
    float   g_vMatSpecularShininess : packoffset(c2.w);

    float   g_fReflectivity         : packoffset(c3.x);
    float   g_fDetailPower          : packoffset(c3.y);
    float   g_fDetailRange          : packoffset(c3.z);

    float2  g_vDetailTile0          : packoffset(c4.x);
    float2  g_vDetailTile1          : packoffset(c4.z);
    float2  g_vDetailTile2          : packoffset(c5.x);
};

//--------------------------------------------------------------------------------------
// Textures and Samplers
// for texture/samplers, see 'TextureSlot' enum
// tbh we could probably do some of this with reflection too
//--------------------------------------------------------------------------------------

#ifdef DIFFUSE_TEXTURE
VK_BINDING(MaterialDescriptorSet_DiffuseTexture, DescriptorSet_Material) Texture2D    g_diffuseTexture : register(t0);
VK_BINDING(MaterialDescriptorSet_DiffuseTexture, DescriptorSet_Material) SamplerState g_diffuseSampler : register(s0);
#endif

#ifdef NORMAL_TEXTURE
VK_BINDING(MaterialDescriptorSet_NormalTexture,  DescriptorSet_Material) Texture2D    g_normalTexture : register(t1);
VK_BINDING(MaterialDescriptorSet_NormalTexture,  DescriptorSet_Material) SamplerState g_normalSampler : register(s1);
#endif

#ifdef SPECULAR_TEXTURE
VK_BINDING(MaterialDescriptorSet_Specular,       DescriptorSet_Material) Texture2D    g_specularTexture : register(t2);
VK_BINDING(MaterialDescriptorSet_Specular,       DescriptorSet_Material) SamplerState g_specularSampler : register(s2);
#endif

#ifdef HEIGHTMAP_TEXTURE
VK_BINDING(MaterialDescriptorSet_Height,         DescriptorSet_Material) Texture2D    g_heightTexture : register(t3);
VK_BINDING(MaterialDescriptorSet_Height,         DescriptorSet_Material) SamplerState g_heightSampler : register(s3);
#endif

#ifdef REFLECT_TEXTURE
VK_BINDING(MaterialDescriptorSet_Reflect,        DescriptorSet_Material) TextureCube  g_reflectTexture : register(t4);
VK_BINDING(MaterialDescriptorSet_Reflect,        DescriptorSet_Material) SamplerState g_reflectSampler : register(s4);
#endif

#ifdef DETAIL_NORMAL_TEXTURE_0
VK_BINDING(MaterialDescriptorSet_DetailNormal0,  DescriptorSet_Material) Texture2D    g_detailNormal0Texture : register(t5);
VK_BINDING(MaterialDescriptorSet_DetailNormal0,  DescriptorSet_Material) SamplerState g_detailNormal0Sampler : register(s5);
#endif

#ifdef DETAIL_NORMAL_TEXTURE_1
VK_BINDING(MaterialDescriptorSet_DetailNormal1,  DescriptorSet_Material) Texture2D    g_detailNormal1Texture : register(t6);
VK_BINDING(MaterialDescriptorSet_DetailNormal1,  DescriptorSet_Material) SamplerState g_detailNormal1Sampler : register(s6);
#endif

#ifdef DETAIL_NORMAL_TEXTURE_2
VK_BINDING(MaterialDescriptorSet_DetailNormal2,  DescriptorSet_Material) Texture2D    g_detailNormal2Texture : register(t7);
VK_BINDING(MaterialDescriptorSet_DetailNormal2,  DescriptorSet_Material) SamplerState g_detailNormal2Sampler : register(s7);
#endif

#ifdef MASK_TEXTURE
VK_BINDING(MaterialDescriptorSet_DetailNormal2, DescriptorSet_Material) Texture2D    g_maskTexture : register(t8);
VK_BINDING(MaterialDescriptorSet_DetailNormal2, DescriptorSet_Material) SamplerState g_maskSampler : register(s8);
#endif

//--------------------------------------------------------------------------------------
// Fragment shader output (do these need locations?)
//--------------------------------------------------------------------------------------
struct PS_OUTPUT
{
#ifdef DEFERRED_LIGHTING
    float4 diffuseColour    : SV_TARGET0;
    float4 specularColour   : SV_TARGET1;
    TNormal normal          : SV_TARGET2;

    #ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
        float4 position     : SV_TARGET3;

        #ifdef VELOCITY
        float2 velocity     : SV_TARGET4;
        #endif
    #else
        #ifdef VELOCITY
        float2 velocity     : SV_TARGET3;
        #endif
    #endif

#else
    float4 finalColour      : SV_TARGET0;

    #ifdef VELOCITY
    float2 velocity         : SV_TARGET1;
    #endif
#endif
};

//--------------------------------------------------------------------------------------
// Helpers
//--------------------------------------------------------------------------------------
#ifdef REFLECT_TEXTURE
float3 Reflect(
    float3          vPositionView,
    float3          vNormalView)
{
    float3 vertexToEye = -normalize(-vPositionView); // double negative
    float3 lightReflect = normalize(reflect(vertexToEye, vNormalView));

    // transform reflect vector back to world space for the texture lookup
    lightReflect = mul(lightReflect, g_mInvView);

    return g_reflectTexture.Sample(g_reflectSampler, lightReflect).rgb * g_fReflectivity;
}
#endif

float3 SampleNormal(Texture2D tex, SamplerState samp, float2 uv)
{
    float3 vBump = tex.Sample(samp, uv).xyz;
#ifdef NORMAL_TEXTURE_ALREADY_X2BIASED
    vBump = vBump.xyz;
#else
    vBump = vBump = (vBump * 2.0f) - 1.0f;
#endif
    return vBump;
}

float3 SampleDetailNormal(Texture2D tex, SamplerState samp, float2 uv)
{
    // TODO: something with g_vDetailPower, g_vDetailRange
    return SampleNormal(tex, samp, uv);
}

//--------------------------------------------------------------------------------------
// Pixel Shader
//--------------------------------------------------------------------------------------
void main(VS_TO_FS Input, out PS_OUTPUT Output)
{
    #ifdef HEIGHTMAP_TEXTURE
    {
        // sample neighbours
        float fHeightT = g_heightTexture.Sample(g_heightSampler, Input.vTexCoordT).r;
        float fHeightB = g_heightTexture.Sample(g_heightSampler, Input.vTexCoordB).r;
        float fHeightL = g_heightTexture.Sample(g_heightSampler, Input.vTexCoordL).r;
        float fHeightR = g_heightTexture.Sample(g_heightSampler, Input.vTexCoordR).r;

        // calculate bump from neighbours
        float3 vBump;
        float scale = 0.7f;
        vBump.x = (fHeightR - fHeightL) * scale;
        vBump.y = (fHeightT - fHeightB) * scale;
        vBump.z = 1.0f - sqrt(
            (vBump.y * vBump.y) +
            (vBump.x * vBump.x));
        vBump = normalize(vBump);

        // transform texture space to world space
        Input.vNormal =
            vBump.x * Input.vTangent +
            vBump.y * Input.vBiNormal +
            vBump.z * Input.vNormal;
    }
    #endif

    #if defined(DETAIL_NORMAL_TEXTURE_0) || defined(DETAIL_NORMAL_TEXTURE_2) || defined(DETAIL_NORMAL_TEXTURE_2)
    float detailFade;
    {
        float3 delta = float3(g_fDetailPower, g_fDetailPower, g_fDetailPower) - Input.vPositionView;
        float distSqr = dot(delta, delta);
        float dist = sqrt(distSqr);
        detailFade = saturate(g_fDetailRange - dist);
    }
    #endif

    #ifdef NORMAL_TEXTURE
    {
        float2 normalUV = NORMAL_TEXTURE_TEXCOORD;
        float3 vBump = SampleNormal(g_normalTexture, g_normalSampler, normalUV);

        #if defined(DETAIL_NORMAL_TEXTURE_0) || defined(DETAIL_NORMAL_TEXTURE_2) || defined(DETAIL_NORMAL_TEXTURE_2)
        float3 vDetailBump = float3(0, 0, 0);
        #endif

        #ifdef DETAIL_NORMAL_TEXTURE_0
        vDetailBump += SampleDetailNormal(g_detailNormal0Texture, g_detailNormal0Sampler, normalUV * g_vDetailTile0);
        #endif

        #ifdef DETAIL_NORMAL_TEXTURE_1
        vDetailBump += SampleDetailNormal(g_detailNormal1Texture, g_detailNormal1Sampler, normalUV * g_vDetailTile1);
        #endif

        #ifdef DETAIL_NORMAL_TEXTURE_2
        vDetailBump += SampleDetailNormal(g_detailNormal2Texture, g_detailNormal2Sampler, normalUV * g_vDetailTile2);
        #endif

        #if defined(DETAIL_NORMAL_TEXTURE_0) || defined(DETAIL_NORMAL_TEXTURE_2) || defined(DETAIL_NORMAL_TEXTURE_2)
        vBump += vDetailBump * 0.33f;
        #endif

        // transform texture space to world space
        Input.vNormal =
            vBump.x * Input.vTangent +
            vBump.y * Input.vBiNormal +
            vBump.z * Input.vNormal;
        Input.vNormal = normalize(Input.vNormal);
    }
    #endif
    
    //

    float4 colour = float4(1, 1, 1, 1);

    #ifdef DIFFUSE_TEXTURE
    colour = g_diffuseTexture.Sample(g_diffuseSampler, DIFFUSE_TEXTURE_TEXCOORD);
    #endif

    #ifdef DIFFUSE_COLOUR
    colour *= g_vDiffuseColour;
    #endif

    #ifdef VERTEX_COLOURS
    colour *= Input.vColour;
    #endif

    #ifdef OBJECT_FADE 
    colour.a *= g_fade;//colour.rgb *= g_fade;
    #endif

#ifdef MASK_TEXTURE
    // could blend it away, but in deferred i'd rather not have the write at all
    // forcing top mip helps reduce artefacts as camera zooms in/out, a mip bias might be preferable
    // tbh, we'd probably be better off forcing this to the transparent pass and using alpha
    float mask = g_maskTexture.SampleLevel(g_maskSampler, MASK_TEXTURE_TEXCOORD, 0);

    #ifdef MASK_USE_AS_TRANSPARENCY
    // implementation elsewhere
    #else
    if (mask < 1.0f)
        discard;
    #endif
#endif

#ifdef DEFERRED_LIGHTING
    //
    // deferred lighting
    //

    // tbh: not really sure where this goes
    #ifdef REFLECT_TEXTURE
    colour.rgb += Reflect(Input.vPositionView, Input.vNormal);
    #endif

    // diffuse
    Output.diffuseColour = colour;

    // specular colour
    Output.specularColour.rgb = 1.0f;
    #ifdef SPECULAR_TEXTURE
    Output.specularColour.rgb *= g_specularTexture.Sample(g_specularSampler, SPECULAR_TEXTURE_TEXCOORD).rrr;
    #endif
    Output.specularColour.rgb *= g_vMatSpecularColour;

    // specular shininess (power)
    Output.specularColour.a = PackSpecPower(g_vMatSpecularShininess); // tbh, we could do this from cpp

    // normal
    Output.normal = PackNormal(Input.vNormal);

    // depth
    //Output.depth = length(Input.vPositionView.z);

    #if defined(DEFERRED_LIGHTING_DEBUG_POS_BUFFER) && defined(LIGHTING)
    //
    Output.position = float4(Input.vPositionView, 1);
    #endif
#else
    //
    // forward rendering code
    //

    #ifdef LIGHTING
    float3 specColour = g_vMatSpecularColour;

    #ifdef SPECULAR_TEXTURE
    specColour *= g_specularTexture.Sample(g_specularSampler, SPECULAR_TEXTURE_TEXCOORD).rrr;
    #endif

    colour.rgb = ApplyLighting(
        g_lighting,
        Input.vPositionView,
        Input.vNormal,
        colour.rgb, // diffuse
        specColour,
        g_vMatSpecularShininess);
    #endif

    #ifdef REFLECT_TEXTURE
    colour.rgb += Reflect(Input.vPositionView, Input.vNormal);
    #endif

    #ifdef MASK_USE_AS_TRANSPARENCY
    colour.a = mask;
    #endif

    Output.finalColour = colour;
#endif

#ifdef VELOCITY
    Output.velocity = 
        Input.vCurrPos.xy / Input.vCurrPos.w - 
        Input.vLastPos.xy / Input.vLastPos.w;
    
    #if 0 // DEBUG!
        #ifdef DEFERRED_LIGHTING
        Output.diffuseColour.rg = Output.velocity;
        #else
        Output.finalColour.rg = Output.velocity;
        #endif
    #endif
#endif
}
