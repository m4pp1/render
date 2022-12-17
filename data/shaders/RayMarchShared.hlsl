struct VS_TO_FS
{
    VK_LOCATION(EVulkanLayout_TexCoord0)        float2 vTexCoord0   : TEXCOORD0;
    VK_LOCATION(EVulkanLayout_TexCoord1)        float3 vPositionWorld : TEXCOORD1;
    VK_LOCATION(EVulkanTrans_PositionView)      float3 vPositionView : TEXCOORD3;
    /*location not needed*/                     float4 vPositionClip: SV_POSITION;
};
