#include "CommonVertex.hlsl"
#include "TerrainShared.hlsl"

VK_BINDING(MaterialDescriptorSetBinding_FirstVertMaterialUniformBuffer + 4, DescriptorSet_Material) cbuffer cbData : register(b4)
{
    float4      g_clipPlane;
    float       g_pixelSize;
    //float       g_textureTiling[5];
    float       g_textureTiling0;   // TODO: likely this can become an array against once we pad to float4
    float       g_textureTiling1;
    float       g_textureTiling2;
    float       g_textureTiling3;
    float       g_textureTiling4;
    matrix      g_tangentMatrix;    // MAT_TODO: reusable? or too much data
    matrix      g_binormalMatrix;
};

struct VertexIn
{
    VK_LOCATION(EVulkanLayout_Position)     float3      pos     : POSITION;
    VK_LOCATION(EVulkanLayout_TexCoord0)    float2      uv      : TEXCOORD0;

#ifdef CPU_TERRAIN
    VK_LOCATION(EVulkanLayout_Normal)       float3      normal  : NORMAL;
    #ifdef CPU_BLEND
    VK_LOCATION(EVulkanLayout_TexCoord1)    float4      blend   : TEXCOORD1;
    #endif
#endif
};

// MAT_TODO: i guess possibly we could auto-offset for vertex and fragment and use the registers directly?
VK_BINDING(MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture + 0, DescriptorSet_Material)   Texture2D    g_heightTexture : register(t0);
VK_BINDING(MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture + 0, DescriptorSet_Material)   SamplerState g_heightSampler : register(s0);

#ifdef USE_ROUGHNESS_TO_DEEPEN_SEA
VK_BINDING(MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture + 1, DescriptorSet_Material)   Texture2D    g_roughnessTexture : register(t1);
VK_BINDING(MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture + 1, DescriptorSet_Material)   SamplerState g_roughnessSampler : register(s1);
#endif

float SampleGround(float2 uv)
{
    float height = g_heightTexture.SampleLevel(g_heightSampler, uv, 0).r;

#ifdef USE_ROUGHNESS_TO_DEEPEN_SEA
    float seaLevel = -g_clipPlane.w;
    float seaMask = g_roughnessTexture.SampleLevel(g_roughnessSampler, uv, 0).r;
    float floor = seaLevel;//g_underSeaThreshold;
    if (height < floor && seaMask > 0)
    {
        float a = height / floor;
        height -= a * a;
    }
#endif

    return height;
}

VertexToPixel main( const VertexIn Input )
{
    VertexToPixel Output;
    float4 inputPos = float4(Input.pos, 1);

    MatrixData matrixData;
    FillMatrixData(matrixData);

#ifdef CPU_TERRAIN
    float height = inputPos.y;
#else
    float height = SampleGround(Input.uv);
    inputPos.y = height;
#endif

    //
    Output.pos = inputPos;
    Output.pos = mul(Output.pos, matrixData.modelViewProj);

    //
    float maxHeight = (float)146 / (float)255;
    Output.posView.w = height / maxHeight;

#ifdef CPU_TERRAIN
    float3 normal = Input.normal;

    Output.normal = mul(normal, (float3x3)matrixData.modelView);
    Output.binormal = mul(Output.normal, (float3x3)g_binormalMatrix);
    Output.tangent = mul(Output.normal, (float3x3)g_tangentMatrix);
#else
    // normal is calculated in vertex shader by neighbour sampling
    float2 offsets[4] =
    {
        float2( 0, 1),
        float2( 0,-1),
        float2(-1, 0),
        float2( 1, 0),
    };

    float heightT = g_heightTexture.SampleLevel(g_heightSampler, Input.uv + offsets[0] * g_pixelSize, 0).r / maxHeight;
    float heightB = g_heightTexture.SampleLevel(g_heightSampler, Input.uv + offsets[1] * g_pixelSize, 0).r / maxHeight;
    float heightL = g_heightTexture.SampleLevel(g_heightSampler, Input.uv + offsets[2] * g_pixelSize, 0).r / maxHeight;
    float heightR = g_heightTexture.SampleLevel(g_heightSampler, Input.uv + offsets[3] * g_pixelSize, 0).r / maxHeight;

    float3 normal;
    normal.x = (heightL - heightR);
    normal.z = (heightT - heightB);
    normal.y = 1.0f - sqrt((normal.x*normal.x) + (normal.z * normal.z));
    normal = normalize(normal);

    Output.normal = mul(normal, (float3x3)matrixData.modelView);
    // weird, but hopefully ok
    Output.binormal = mul(Output.normal, (float3x3)g_binormalMatrix);
    Output.tangent = mul(Output.normal, (float3x3)g_tangentMatrix);
#endif

    //
    float3 pos = mul(inputPos.xyz, (float3x3)matrixData.model);

    Output.uvBase = Input.uv;
#ifdef NON_DEPENDANT_READS
    float3 uvpos0 = float3(pos * g_textureTiling0);
    float3 uvpos1 = float3(pos * g_textureTiling1);
    float3 uvpos2 = float3(pos * g_textureTiling2);
    float3 uvpos3 = float3(pos * g_textureTiling3);
    float3 uvpos4 = float3(pos * g_textureTiling4);

    // xy xz yz
    Output.uv0 = float4(uvpos0.xy, uvpos0.xz);
    Output.uv1 = float4(uvpos0.yz, uvpos1.xy);
    Output.uv2 = float4(uvpos1.xz, uvpos1.yz);

    Output.uv3 = float4(uvpos2.xy, uvpos2.xz);
    Output.uv4 = float4(uvpos2.yz, uvpos3.xy);
    Output.uv5 = float4(uvpos3.xz, uvpos3.yz);

    Output.uv6 = float4(uvpos4.xy, uvpos4.xz);
    Output.uv7 = float4(uvpos4.yz, 0, 0);
#else
    Output.uv0 = float3(pos * g_textureTiling0);
    Output.uv1 = float3(pos * g_textureTiling1);
    Output.uv2 = float3(pos * g_textureTiling2);
    Output.uv3 = float3(pos * g_textureTiling3);
    Output.uv4 = float3(pos * g_textureTiling4);
#endif
    Output.normalWorld = mul(normal, (float3x3)matrixData.model);

//#ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
    Output.posView.xyz = (float3)mul(inputPos, matrixData.modelView);
//#endif

#ifdef CLIPPING
    Output.clip = dot(mul(inputPos, matrixData.model), g_clipPlane);
#endif

#ifdef CPU_BLEND
    Output.blend = Input.blend;
#endif

#ifdef VELOCITY
    Output.vCurrPos = mul(inputPos, matrixData.modelViewProj);
    Output.vLastPos = mul(inputPos, matrixData.prevModelViewProj);
#endif

    //
    return Output;
}
