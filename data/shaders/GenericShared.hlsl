// i hate this, but at least it's shared now
#if defined(HAS_TANGENTS_AND_BINORMALS)
    #define HAS_TANGENTS
    #define HAS_BINORMALS
#endif

struct VS_TO_FS
{
    #if defined(LIGHTING) || defined(USE_POSITION_AS_NORMAL)
    VK_LOCATION(EVulkanLayout_Normal)           float3 vNormal      : NORMAL;
    #ifdef HAS_TANGENTS
    VK_LOCATION(EVulkanLayout_BiNormal)         float3 vBiNormal    : BINORMAL;
    VK_LOCATION(EVulkanLayout_Tangent)          float3 vTangent     : TANGENT;
    #endif
    #endif

    #ifdef HAS_UV_CHANNEL_0
    VK_LOCATION(EVulkanLayout_TexCoord0)        float2 vTexCoord0   : TEXCOORD0;
    #endif

    #ifdef HAS_UV_CHANNEL_1
    VK_LOCATION(EVulkanLayout_TexCoord1)        float2 vTexCoord1   : TEXCOORD1;
    #endif

    #ifdef HAS_UV_CHANNEL_2
    VK_LOCATION(EVulkanLayout_TexCoord2)        float2 vTexCoord2   : TEXCOORD2;
    #endif

    #if defined(LIGHTING)
    VK_LOCATION(EVulkanTrans_PositionView)      float3 vPositionView : TEXCOORD3;
    #endif

    #ifdef HEIGHTMAP_TEXTURE
    VK_LOCATION(EVulkanTrans_HeightMapT)        float2 vTexCoordT : TEXCOORD4;
    VK_LOCATION(EVulkanTrans_HeightMapB)        float2 vTexCoordB : TEXCOORD5;
    VK_LOCATION(EVulkanTrans_HeightMapL)        float2 vTexCoordL : TEXCOORD6;
    VK_LOCATION(EVulkanTrans_HeightMapR)        float2 vTexCoordR : TEXCOORD7;
    #endif

    #ifdef VERTEX_COLOURS
    VK_LOCATION(EVulkanLayout_Colour0)          float4 vColour      : COLOR0;
    #endif

    /*location not needed*/                     float4 vPositionClip: SV_POSITION;

    #ifdef VELOCITY
    VK_LOCATION(EVulkanTrans_CurrPos)           float4 vCurrPos : TEXCOORD8; // don't try to use vPositionClip instead :P
    VK_LOCATION(EVulkanTrans_LastPos)           float4 vLastPos : TEXCOORD9;
    #endif

    //float4 vSize        : PSIZE; // http://answers.unity3d.com/questions/807548/how-do-i-use-psize-in-a-unity-454-shader.html (tbh, didn't help)
};
