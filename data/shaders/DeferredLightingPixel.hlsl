#include "CommonPixel.hlsl"
#include "Lighting.hlsl"
#include "DeferredLightingShared.hlsl"

#ifdef VULKAN_USE_SINGLE_LIGHT_PUSH_CONSTANTS
#include "VulkanSingleLightPushConstants.hlsl"
#endif

//--------------------------------------------------------------------------------------
// Textures and Samplers
//--------------------------------------------------------------------------------------
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material) Texture2D    g_diffuseTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material) SamplerState g_diffuseSampler : register(s0);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material) Texture2D    g_specularTexture : register(t1);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material) SamplerState g_specularSampler : register(s1);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 2, DescriptorSet_Material) Texture2D    g_normalTexture : register(t2);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 2, DescriptorSet_Material) SamplerState g_normalSampler : register(s2);

#ifdef TILED_LIGHTING
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 3, DescriptorSet_Material) Texture3D<uint2>    g_tileTexture       : register(t3);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 3, DescriptorSet_Material) SamplerState g_tileSampler : register(s3); // HACK: because i expect textures and samplers to match now

// TODO: why isn't this outside the ifdef, with it as t/s3?!
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 4, DescriptorSet_Material) Texture2D    g_depthTexture : register(t4);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 4, DescriptorSet_Material) SamplerState g_depthSampler : register(s4);

// TODO: handle this for non-tiled
// TODO: also this would ideally be a texture array
#ifdef USE_SHADOWS
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 5, DescriptorSet_Material) Texture2D    g_shadowTexture : register(t5);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 5, DescriptorSet_Material) SamplerState g_shadowSampler : register(s5);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 6, DescriptorSet_Material) SamplerState g_shadowCustomSampler : register(s6);
#endif

#else
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 3, DescriptorSet_Material) Texture2D    g_depthTexture : register(t3);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 3, DescriptorSet_Material) SamplerState g_depthSampler : register(s3);
#endif

#ifdef TILED_LIGHTING
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + MaterialUniformSlot_Effect, DescriptorSet_Material) cbuffer g_LightIndex : register(b4)
{
    //float       m_zScale, m_zBias, m_pad1, m_pad2;
    float       m_zNear, m_zFar, m_pad1, m_pad2;
}

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialStorageBuffer + 0, DescriptorSet_Material) StructuredBuffer<int>          m_index : register(t10);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialStorageBuffer + 1, DescriptorSet_Material) StructuredBuffer<LightData>    m_light : register(t11);
#endif

//--------------------------------------------------------------------------------------
// Input / Output structures
//--------------------------------------------------------------------------------------

struct PSOutput
{
    float4 finalColour : SV_TARGET0;
    #ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
    float4 position    : SV_TARGET1;
    #endif
};

//--------------------------------------------------------------------------------------
// Pixel Shader
//--------------------------------------------------------------------------------------
PSOutput main(VS_TO_FS Input)
{
    // sample from our MRT inputs
    float4 diffuse  = g_diffuseTexture.Sample(  g_diffuseSampler,  Input.vUV);
    float4 specular = g_specularTexture.Sample( g_specularSampler, Input.vUV);
    float3 normal   = g_normalTexture.Sample(   g_normalSampler,   Input.vUV).xyz; // TODO: any normal unpacking here
    float  depthNDC = g_depthTexture.Sample(    g_depthSampler,    Input.vUV).r;

    normal = UnpackNormal(normal);
    normal = normalize(normal);

    specular.a = UnpackSpecPower(specular.a);

    // reconstruct position
    float linearDepth = GetLinearDepth(depthNDC);

#ifdef WORLD_SPACE_INTER_IN_PS // see vertex shader
    float3 positionVS = Input.vViewRay; // the vViewRay was actually the position
    Input.vViewRay = float3(positionVS.xy / positionVS.z, 1.0f);
#endif

    float3 vPositionView = Input.vViewRay * linearDepth;

#if 1
    // setup for normal deferred lighting. this uses the lights supplied through defines
    // if you just want tiled lighting, without ANY global lights, you could strip this out
    
    DeviceMultiLightData lightData;
    #ifdef VULKAN_USE_SINGLE_LIGHT_PUSH_CONSTANTS
    lightData.g_vAmbient = float3(0, 0, 0);
    lightData.g_lights[0] = g_light;
    #else
    lightData = g_lighting;
    #endif

    // lighting
    float3 colour = ApplyLighting(
        lightData,
        vPositionView,
        normal,
        diffuse.rgb,
        specular.rgb,
        specular.a);

    #if defined(WORLD_SPACE) && 0 // debug to check backfaces (and background) aren't getting this shader run on them
    float lum = 0.1f;
    colour = float3(lum, lum, lum);
    #endif
#else
    float3 colour = float3(0, 0, 0);
#endif

#if defined(TILED_LIGHTING)
    {
        // setup from ApplyLighting()
        PixelData pix;
        pix.vPositionView = vPositionView;
        pix.vNormalView = normal;
        pix.vDiffuseColour = GammaToLinear(diffuse.rgb);
        pix.vSpecularColour = specular.rgb;
        pix.fSpecularPower = specular.a;

        float3 tiledColour = pix.vDiffuseColour * g_lighting.g_vAmbient;

        // read light index,count from tile data
        int tileW;
        int tileH;
        int tileD;
        g_tileTexture.GetDimensions(tileW, tileH, tileD);

        int u = Input.vUV.x * tileW;
        int v = Input.vUV.y * tileH;
        #if 0
        uint zTile = uint(max(log2(linearDepth) * m_zScale + m_zBias, 0.0));
        #else
        float z = (linearDepth - m_zNear) / (m_zFar - m_zNear);
        uint zTile = z * tileD;
        #endif

        uint2 data = g_tileTexture.Load(int4(u, v, zTile, 0));

        uint lightIndexOffset = data.r;
        uint lightIndexCount  = data.g;

        // iterate over lights, using index data and accumulating into tiledColour
        for (uint i = 0; i < lightIndexCount; ++i)
        {
            uint array_index = lightIndexOffset + i;
            uint light = m_index[array_index].x;

            #if 1 // light properly
            tiledColour += ApplyPosLight(pix, m_light[light]);
            #else // just make the tile visible
            tiledColour += float3(0.01f, 0.01f, 0.01f);
            #endif
        }

        // gamma convert (as per end of ApplyLighting())
        tiledColour = LinearToGamma(tiledColour);

        //tiledColour = float3(zTile, 0, 0);
        //tiledColour = float3(data.x, data.y, 0);

        colour += tiledColour;
    }
#endif

#ifdef USE_SHADOWS
    LightData shadowLight = lightData.g_lights[0];

    // bias for "shadow acne" - https://learnopengl.com/Advanced-Lighting/Shadows/Shadow-Mapping
    float magic = 0.01f; // we seem to have significant scale differences compared to samples
    #if 1
    const float bias = lightData.g_shadowGlobals.m_shadowBias * magic;
    #elif 0
    const float bias = 0;
    #else
    const float scale = 0.05f  * magic;
    const float limit = 0.005f * magic;
    const float bias = max(scale * (1.0 - dot(normal, shadowLight.m_vLightPosDir)), limit);
    #endif

    // it's technically cheaper to transform the original worldspace vertex into light viewproj space
    // then pass it accross in v2p, but i'd rather aim for having support for multiple shadows

    float4 vPositionView4 = float4(vPositionView, 1.0f);
    float4 vPositionWorld = mul(vPositionView4, g_mInvView);
    float4 vPositionLight = mul(vPositionWorld, shadowLight.m_shadowMatrix);
    // perspective divide, output in clip space (-1 .. 1)
    float3 vProj = vPositionLight.xyz / vPositionLight.w;
    // NDC (0..1)
    float2 shadowUV = vProj.xy;
    shadowUV.y *= -1.0f;
    shadowUV = shadowUV * 0.5f + 0.5f;
    // sample
    float shadowDepth = g_shadowTexture.Sample(g_shadowCustomSampler, shadowUV).r;
    float shadow = ((vProj.z - bias) > shadowDepth) ? 1.0f : 0.0f;
    // fix for sampling past the depth of the shadow volume (xy are handled by sampler's border clamp)
    if (vProj.z > 1.0f)
        shadow = 0.0f;

    colour *= (1.0f - shadow); // TODO: shadowing shouldn't be applied to the ambient term
    //colour.r = shadow;
    //colour.rg = shadowUV; colour.b = shadow;
#endif

    // final 
    PSOutput ret;

    ret.finalColour = float4(colour, 1.0f); // or maybe: a = diffuse.a?

    #ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
    ret.position = float4(vPositionView,0);
    #endif

    //ret.finalColour.rgb = specular.rgb;
    //ret.finalColour.rgb = diffuse.rgb;
    //ret.finalColour.rgb = normal;
    //ret.finalColour.rgb = linearDepth / 1000.0f;

    return ret;
}
