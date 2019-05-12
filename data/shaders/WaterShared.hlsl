struct WaterVertexToPixel
{
    float4      pos     : SV_POSITION;
    float3      normal  : NORMAL;
    float2      uv      : TEXCOORD0;
    float4      posView : TEXCOORD1;
    float       inland : TEXCOORD2;
    float4      reflPosView : TEXCOORD3;
};
