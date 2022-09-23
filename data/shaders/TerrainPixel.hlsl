#include "CommonPixel.hlsl"
#include "TerrainShared.hlsl"
#include "Lighting.hlsl"
#include "Shadows.hlsl"

// workaround simple planar sampling by sampling in 3 axes, and weighting by normal
#define TRI_PLANAR_TEXTURE_PROJECTION

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + 4, DescriptorSet_Material) cbuffer cbData : register(b4)
{
    float3      g_mudNoiseTiling;
    float       g_forceRockAngle;
    float       g_normalMapInfluence;
    float       g_normalZBias;
    float       g_normalZFalloff;

#ifdef TERRAIN_DYNAMIC_BLENDS // define set from cpp
    float       g_startSand;
    float       g_startGrass;
    float       g_startRock;
    float       g_startSnow;
#endif
};

static const float g_transition = 0.1f;

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   Texture2DArray  g_colourTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0, DescriptorSet_Material)   SamplerState    g_colourSampler : register(s0);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)   Texture2DArray  g_normalTexture : register(t1);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1, DescriptorSet_Material)   SamplerState    g_normalSampler : register(s1);

VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 2, DescriptorSet_Material)   Texture2D    g_colourTextureNoise : register(t2);
VK_BINDING(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 2, DescriptorSet_Material)   SamplerState g_colourSamplerNoise : register(s2);

#ifdef USE_SHADOWS // ideally this would move to Shadows.hlsl but unfortuantely the register assignments differ
VK_BINDING(LightingDescriptorSetBinding_ShadowMapTexture, DescriptorSet_Lighting) Texture2D    g_shadowTexture       : register(t14); // lol idk where bindings in other sets start from
VK_BINDING(LightingDescriptorSetBinding_ShadowMapSampler, DescriptorSet_Lighting) SamplerState g_shadowCustomSampler : register(s15); // nb. can't use same texture slot due to custom params
#endif

float Ramp(float x, float mid, float width)
{
    float a = 1.0f - (abs(x - mid) / g_transition);
    float b = a + ((width * 0.5f) / g_transition);
    return max(0.0f, min(1.0f, b));
}

float4 SampleNormal(Texture2DArray tex, SamplerState samp, float3 uvi)
{
    float4 vBump = tex.Sample(samp, uvi);
    vBump = vBump.zyxw;//vBump = (vBump * 2.0f) - 1.0f;
    return vBump;
}

#ifdef NON_DEPENDANT_READS
void TextureSample(Texture2DArray colourTex, SamplerState colourSamp, Texture2DArray normalTex, SamplerState normalSamp, int index, float2 uv1, float2 uv2, float2 uv3, float3 normal, out float4 colourPix, out float4 normalPix)
#else
void TextureSample(Texture2DArray colourTex, SamplerState colourSamp, Texture2DArray normalTex, SamplerState normalSamp, int index, float3 uv, float3 normal, out float4 colourPix, out float4 normalPix)
#endif
{
#ifdef TRI_PLANAR_TEXTURE_PROJECTION
    float3 blendWeights = abs(normal);
    blendWeights = (blendWeights - 0.2f) * 7.0f;
    blendWeights = max(blendWeights, 0);
    blendWeights /= (blendWeights.x + blendWeights.y + blendWeights.z);

#ifdef NON_DEPENDANT_READS
#else
    float2 uv1 = uv.xy;
    float2 uv2 = uv.xz;
    float2 uv3 = uv.yz;
#endif

    float4 col1 = colourTex.Sample(colourSamp, float3(uv1, index));
    float4 col2 = colourTex.Sample(colourSamp, float3(uv2, index));
    float4 col3 = colourTex.Sample(colourSamp, float3(uv3, index));

    float4 nrm1 = SampleNormal(normalTex, normalSamp, float3(uv1, index));
    float4 nrm2 = SampleNormal(normalTex, normalSamp, float3(uv2, index));
    float4 nrm3 = SampleNormal(normalTex, normalSamp, float3(uv3, index));

    colourPix = 
        col1 * blendWeights.xxxx +
        col2 * blendWeights.yyyy +
        col3 * blendWeights.zzzz;

    normalPix = 
        nrm1 * blendWeights.xxxx +
        nrm2 * blendWeights.yyyy +
        nrm3 * blendWeights.zzzz;
#else
    colourPix = colourTex.Sample(colourSamp, float3(uv.xz, index));
    normalPix = SampleNormal(normalTex, normalSamp, float3(uv.xz, index));
#endif
}

PS_OUTPUT main(VertexToPixel Input)
{
    PS_OUTPUT output;

    Input.normal = normalize(Input.normal);
    Input.normalWorld = normalize(Input.normalWorld);

    float4 colourSand, colourGrass, colourRock, colourSnow, colourMud;
    float4 normalSand, normalGrass, normalRock, normalSnow, normalMud;

    #if 1 // texture samples
    #ifdef NON_DEPENDANT_READS
    TextureSample(g_colourTexture, g_colourSampler, g_normalTexture, g_normalSampler, 0, Input.uv0.xy, Input.uv0.zw, Input.uv1.xy, Input.normalWorld, colourSand,  normalSand);
    TextureSample(g_colourTexture, g_colourSampler, g_normalTexture, g_normalSampler, 1, Input.uv1.zw, Input.uv2.xy, Input.uv2.zw, Input.normalWorld, colourGrass, normalGrass);
    TextureSample(g_colourTexture, g_colourSampler, g_normalTexture, g_normalSampler, 2, Input.uv3.xy, Input.uv3.zw, Input.uv4.xy, Input.normalWorld, colourRock,  normalRock);
    TextureSample(g_colourTexture, g_colourSampler, g_normalTexture, g_normalSampler, 3, Input.uv4.zw, Input.uv5.xy, Input.uv5.zw, Input.normalWorld, colourSnow,  normalSnow);
    TextureSample(g_colourTexture, g_colourSampler, g_normalTexture, g_normalSampler, 4, Input.uv6.xy, Input.uv6.zw, Input.uv7.xy, Input.normalWorld, colourMud,   normalMud);
    #else
    TextureSample(g_colourTexture, g_colourSampler, g_normalTexture, g_normalSampler, 0, Input.uv0, Input.normalWorld, colourSand, normalSand);
    TextureSample(g_colourTexture, g_colourSampler, g_normalTexture, g_normalSampler, 1, Input.uv1, Input.normalWorld, colourGrass, normalGrass);
    TextureSample(g_colourTexture, g_colourSampler, g_normalTexture, g_normalSampler, 2, Input.uv2, Input.normalWorld, colourRock, normalRock);
    TextureSample(g_colourTexture, g_colourSampler, g_normalTexture, g_normalSampler, 3, Input.uv3, Input.normalWorld, colourSnow, normalSnow);
    TextureSample(g_colourTexture, g_colourSampler, g_normalTexture, g_normalSampler, 4, Input.uv4, Input.normalWorld, colourMud, normalMud);
    #endif
    #else // replace textures with flat colours (if we remove 'water', so we have 4 channels, we could store blend/channel in a 4 channel texture)
    colourSand  = float4(1, 1, 0, 1);
    colourGrass = float4(0, 1, 0, 1);
    colourRock  = float4(1, 0, 0, 1);
    colourSnow  = float4(1, 1, 1, 1);
    colourMud   = float4(0.5, 0.25, 0, 1);
    #endif

#ifdef TERRAIN_DYNAMIC_BLENDS
#else
    float g_startSand = 0.21f;
    float g_startGrass = 0.31f;
    float g_startRock = 0.56f;
    float g_startSnow = 0.875f;
#endif

    float height = Input.posView.w;//Input.height;

#ifdef CPU_BLEND
    float4 colour;
    float4 normal;

    colour =
        colourSand  * Input.blend[0] +
        colourGrass * Input.blend[1] +
        colourRock  * Input.blend[2] +
        colourSnow  * Input.blend[3];

    normal =
        normalSand  * Input.blend[0] +
        normalGrass * Input.blend[1] +
        normalRock  * Input.blend[2] +
        normalSnow  * Input.blend[3];
#else
    float g_widthSand  = (g_startGrass - g_startSand);
    float g_widthGrass = (g_startRock  - g_startGrass);
    float g_widthRock  = (g_startSnow  - g_startRock);

    float g_midSand  = g_startSand  + g_widthSand / 2.0f;
    float g_midGrass = g_startGrass + g_widthGrass / 2.0f;
    float g_midRock  = g_startRock  + g_widthRock / 2.0f;

    float blendSand  = Ramp(height, g_midSand,  g_widthSand);
    float blendGrass = Ramp(height, g_midGrass, g_widthGrass);
    float blendRock  = Ramp(height, g_midRock,  g_widthRock);
    float blendSnow =  Ramp(height, 1.0f,       (1.0f - g_startSnow) * 2.0f);

    float4 colour;
    float4 normal;

    // mud to grass calculation
    float blendMud = g_colourTextureNoise.Sample(g_colourSamplerNoise, Input.uvBase).r * 1.5f;
    colourGrass = lerp(colourGrass, colourMud, saturate(blendMud));

    // lerp between colours
    if (height < g_startGrass - g_transition)
    {
        colour = colourSand;
        normal = normalSand;
    }
    else if (height < g_startRock - g_transition)
    {
        colour = lerp(colourSand, colourGrass, 1.0f - blendSand);
        normal = lerp(normalSand, normalGrass, 1.0f - blendSand);
    }
    else if (height < g_startSnow - g_transition)
    {
        colour = lerp(colourGrass, colourRock, 1.0f - blendGrass);
        normal = lerp(normalGrass, normalRock, 1.0f - blendGrass);
    }
    else
    {
        colour = lerp(colourRock, colourSnow, 1.0f - blendRock);
        normal = lerp(normalRock, normalSnow, 1.0f - blendRock);
    }

    // force blend towards rock for non-upright normals (ie. sheer faces)
    float verticality = dot(Input.normalWorld, float3(0, 1, 0));
    float rockBlend = saturate(1.0f - (verticality / g_forceRockAngle));
    colour = lerp(colour, colourRock, rockBlend);
    normal = lerp(normal, normalRock, rockBlend);

    // finally FORCE snow for high points
    blendSnow = (height - g_startSnow) / (1.0f - g_startSnow);
    blendSnow = max(blendSnow, 0);
    colour = lerp(colour, colourSnow, blendSnow);
    normal = lerp(normal, normalSnow, blendSnow);
#endif

    // normal maps fade off over distance
    float fade = g_normalMapInfluence - saturate((Input.posView.z + g_normalZBias) / g_normalZFalloff) * g_normalMapInfluence;
    if (fade > 0.01f)
    {
        float3 vertexNormal = Input.normal;
        float3 pixelNormal =
            // from SimplePixel.hlsl
            normal.x * normalize(Input.tangent) +
            normal.y * normalize(Input.binormal) +
            normal.z * normalize(Input.normal);
        normal = float4(lerp(vertexNormal, pixelNormal, fade), 1);
    }
    else
    {
        normal = float4(Input.normal, 1); // ie. throw away the normal we just calculated
    }
    //colour = fade;

#ifdef DEFERRED_LIGHTING
    output.diffuseColour = colour;
    //output.diffuseColour = float4(1, 1, 1, 1);

    float specular = 0.05f;
    output.specularColour = float4(specular, specular, specular, 1); // TODO: use PackSpecPower()?

    #ifdef LANDSCAPE_NORMAL_MAPS
    output.normal = PackNormal(normal);
    #else // optimiser should throw away all the normal work we've done
    output.normal = PackNormal(Input.normal);
    #endif

#else
    output.finalColour.rgb = ApplyLighting(
        g_lighting,
        Input.pos.xyz,
        normal.xyz,//Input.normal,
        colour.rgb,
        float3(0, 0, 0),
        1);

    #ifdef USE_SHADOWS
    float2 shadowUV;
    float shadow = CalculateShadow(g_lighting, Input.posView, g_shadowTexture, g_shadowCustomSampler, shadowUV); // posView would ideally be vPositionView for consistency
    output.finalColour.rgb *= (1.0f - shadow); // TODO: shadowing shouldn't be applied to the ambient term
    #endif

    output.finalColour.a = colour.a;
#endif

#if defined(DEFERRED_LIGHTING_DEBUG_POS_BUFFER) && defined(LIGHTING)
    output.position = Input.posView;
#endif

#ifdef VELOCITY
    output.velocity = PackVelocity(
        Input.vCurrPos.xy / Input.vCurrPos.w -
        Input.vLastPos.xy / Input.vLastPos.w);
#endif

    return output;
}
