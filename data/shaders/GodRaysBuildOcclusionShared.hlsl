// note: we don't need the VK_LOCATION macros here, provided we use the same struct in the vp and fp
struct VS_TO_FS
{
    /*VK_LOCATION(0) */float4  pos       : SV_POSITION;
    /*VK_LOCATION(2) */float2  uvGlow    : TEXCOORD0;
    /*VK_LOCATION(1) */float2  uvScreen  : TEXCOORD1;
};
