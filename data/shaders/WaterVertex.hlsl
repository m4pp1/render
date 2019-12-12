#include "CommonVertex.hlsl"
#include "WaterShared.hlsl"

//#define STRIPPED_DOWN

static const int NumWaterLayer = 2;

struct WaterLayer
{
    float       m_tile;
    float       m_ampl;
    float2      m_speed;
};

VK_BINDING(MaterialDescriptorSetBinding_FirstVertMaterialUniformBuffer + 4, DescriptorSet_Material) cbuffer cbData : register(b4)
{
    matrix      g_reflectionMatrix;         // moved from cbReflection
    WaterLayer  g_waterLayer[NumWaterLayer]; // any array is padded as if it's a float4, so we might as well use float4

    float       g_seaLevel;
    float       g_amplitude;
    float       g_time;
    float       g_tiling;
    float       g_roughnessBoost;
    float2      g_pixelSize;
    float       g_waterNormalY;
};

//cbuffer cbReflection : register(b5) // VertexConstantBufferID_Reflection
//{
//}

struct VertexIn
{
    VK_LOCATION(EVulkanLayout_Position)     float3      pos     : POSITION;
    VK_LOCATION(EVulkanLayout_TexCoord0)    float2      uv      : TEXCOORD0;
};

#ifdef STRIPPED_DOWN
#else
VK_BINDING(MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture + 0, DescriptorSet_Material)   Texture2D    g_roughnessTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture + 0, DescriptorSet_Material)   SamplerState g_roughnessSampler : register(s0);

VK_BINDING(MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture + 1, DescriptorSet_Material)   Texture2D    g_waterTexture : register(t1);
VK_BINDING(MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture + 1, DescriptorSet_Material)   SamplerState g_waterSampler : register(s1);
#endif

float3 SampleLayer(float2 uv)
{
#ifdef STRIPPED_DOWN
    return float3(0, 1, 0);
#else
    float3 texNormal = g_waterTexture.SampleLevel(g_waterSampler, uv, 0).rgb;
#ifdef NORMAL_TEXTURE_ALREADY_X2BIASED
#else
    texNormal.rg = (texNormal.rg * 2.0f) - 1.0f;
#endif

    float3 normal;
    normal.x = texNormal.r;
    normal.y = 0;
    normal.z = texNormal.g;

    return normal;
#endif
}

float3 Sample(float2 baseUV)
{
#ifdef STRIPPED_DOWN
    return float3(0, 1, 0);
#else
    float3 normal = float3(0, 0, 0);
    float roughness = saturate(g_roughnessTexture.SampleLevel(g_roughnessSampler, baseUV, 0).r +g_roughnessBoost);

    for (int i = 0; i < NumWaterLayer; ++i)
    {
        float tile   = g_waterLayer[i].m_tile;
        float ampl   = g_waterLayer[i].m_ampl * roughness;
        float2 speed = g_waterLayer[i].m_speed;

        float2 uv = baseUV * tile + (speed * g_time);
        float3 n = SampleLayer(uv);

        normal += n * ampl * (1.0f / (float)NumWaterLayer);
    }

    normal.y = g_waterNormalY;
    normal = normalize(normal);

    return normal;
#endif
}

WaterVertexToPixel main( VertexIn input )
{
    WaterVertexToPixel output;

    MatrixData matrixData;
    FillMatrixData(matrixData);

    // position for wave
    float2 uv = input.uv;
    float3 normal = Sample(uv);

    float4 pos = float4(input.pos, 1);
    pos.y = g_seaLevel;
    pos.y += (1.0f - normal.y) * g_amplitude;

    output.pos = mul(pos, matrixData.modelViewProj);
    output.posView = mul(pos, matrixData.modelView);

    //
    output.reflPosView = mul(pos, g_reflectionMatrix);

    //
    output.normal = mul(normal, (float3x3)matrixData.modelView);

    // uv
    output.uv = input.uv * g_tiling;

    // inland
#ifdef STRIPPED_DOWN
    output.inland = 0.0f;
#else
    output.inland = 1.0f - g_roughnessTexture.SampleLevel(g_roughnessSampler, input.uv, 0).r;
#endif

    //
    return output;
}
