
#if defined(VERTEX_SHADER)
    #define SLOT_BASE MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture
#elif defined(PIXEL_SHADER)
    #define SLOT_BASE MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture
#else
    #error neither VERTEX_SHADER nor PIXEL_SHADER defined
#endif

VK_BINDING(SLOT_BASE + 0, DescriptorSet_Material)   Texture2D    g_roughnessTexture : register(t0);
VK_BINDING(SLOT_BASE + 0, DescriptorSet_Material)   SamplerState g_roughnessSampler : register(s0);

#ifdef WATER_USE_NORMAL_MAP_ARRAY
VK_BINDING(SLOT_BASE + 1, DescriptorSet_Material)   Texture2DArray  g_waterTexture : register(t1);
#else
VK_BINDING(SLOT_BASE + 1, DescriptorSet_Material)   Texture2D       g_waterTexture : register(t1);
#endif
VK_BINDING(SLOT_BASE + 1, DescriptorSet_Material)   SamplerState    g_waterSampler : register(s1);

#define SLOT_FRAG (SLOT_BASE + 2)

struct WaterLayer
{
    float       m_tile;
    float       m_ampl;
    float2      m_speed;
};

static const int NumWaterLayer = 2;

struct WaterVars
{
    WaterLayer  g_waterLayer[NumWaterLayer]; // any array is padded as if it's a float4, so we might as well use float4
    float       g_amplitude;
    float       g_time;
    float       g_roughnessBoost;
    float       g_waterNormalY;
};

float3 SampleLayer(float2 uv, int arrayIndex)
{
#ifdef WATER_USE_NORMAL_MAP_ARRAY
    float3 texNormal = g_waterTexture.SampleLevel(g_waterSampler, float3(uv, (float)arrayIndex), 0).rgb;
#else
    float3 texNormal = g_waterTexture.SampleLevel(g_waterSampler, uv, 0).rgb;
#endif

#ifdef NORMAL_TEXTURE_ALREADY_X2BIASED
#else
    texNormal.rg = (texNormal.rg * 2.0f) - 1.0f;
#endif

    float3 normal;
    normal.x = texNormal.r;
    normal.y = 0;
    normal.z = texNormal.g;

    return normal;
}

float3 Sample(WaterVars waterVars, float2 baseUV)
{
    float3 normal = float3(0, 0, 0);
    float roughness = saturate(g_roughnessTexture.SampleLevel(g_roughnessSampler, baseUV, 0).r + waterVars.g_roughnessBoost);

    for (int i = 0; i < NumWaterLayer; ++i)
    {
        float tile =   waterVars.g_waterLayer[i].m_tile;
        float ampl =   waterVars.g_waterLayer[i].m_ampl * roughness;
        float2 speed = waterVars.g_waterLayer[i].m_speed;

        float2 uv = baseUV * tile + (speed * waterVars.g_time);
        float3 n = SampleLayer(uv, i);

        normal += n * ampl * (1.0f / (float)NumWaterLayer);
    }

    normal.y = waterVars.g_waterNormalY;
    normal = normalize(normal);

    return normal;
}

#ifdef PIXEL_SHADER
struct WaterNormalFragment
{
    WaterVars   g_waterVars;
    matrix      g_modelMatrix;
};

float3 FragmentSampleWaterNormal(WaterNormalFragment frag, float2 baseUV, matrix view)
{
    float3 normal = Sample(frag.g_waterVars, baseUV);

    normal = mul(normal, (float3x3)frag.g_modelMatrix);
    normal = mul(normal, (float3x3)view);

    return normal;
}
#endif

struct WaterVertexToPixel
{
    float4      pos     : SV_POSITION;
    float3      normal  : NORMAL;
    float2      baseUV  : TEXCOORD0;
    float2      scaledUV: TEXCOORD1;
    float4      posView : TEXCOORD2;
    float       inland  : TEXCOORD3;
    float4      reflPosView : TEXCOORD4;
};
