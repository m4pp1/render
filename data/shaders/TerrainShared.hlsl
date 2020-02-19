struct VertexToPixel
{
    float4      pos     : SV_POSITION;
    float3      normal  : NORMAL;
    float3      binormal: BINORMAL;
    float3      tangent : TANGENT;
#ifdef NON_DEPENDANT_READS
    float4      uv0     : TEXCOORD1;
    float4      uv1     : TEXCOORD2;
    float4      uv2     : TEXCOORD3;
    float4      uv3     : TEXCOORD4;
    float4      uv4     : TEXCOORD5;
    float4      uv5     : TEXCOORD6;
    float4      uv6     : TEXCOORD7;
    float4      uv7     : TEXCOORD8;
#else
    float3      uv0     : TEXCOORD1;
    float3      uv1     : TEXCOORD2;
    float3      uv2     : TEXCOORD3;
    float3      uv3     : TEXCOORD4;
    float3      uv4     : TEXCOORD5;
#endif
    float3      normalWorld : TEXCOORD9;
    float2      uvBase  : TEXCOORD10;
    //#ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
    float4      posView : TEXCOORD11; // height stored in posView.w
                                      //#endif
#ifdef CPU_BLEND
    float4      blend   : TEXCOORD12;
#endif
#ifdef CLIPPING
    float       clip : SV_ClipDistance0;
#endif

#ifdef VELOCITY
    VK_LOCATION(EVulkanTrans_CurrPos)           float4 vCurrPos : TEXCOORD13; // don't try to use vPositionClip instead :P
    VK_LOCATION(EVulkanTrans_LastPos)           float4 vLastPos : TEXCOORD14;
#endif
};
