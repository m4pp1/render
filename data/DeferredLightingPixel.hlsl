//--------------------------------------------------------------------------------------
// Globals
//--------------------------------------------------------------------------------------
cbuffer cbPerFrame : register(b0)
{
    float4      g_vEyeWorldPos          : packoffset(c0);
    float3      g_vLightDir             : packoffset(c1);
    float       g_fAmbient              : packoffset(c1.w);
    float2      g_vDepthPlanes          : packoffset(c2);
    float       g_fViewZ                : packoffset(c2.z);
    float4x4    g_matInvProjection      : packoffset(c3);
};

//--------------------------------------------------------------------------------------
// Textures and Samplers
//--------------------------------------------------------------------------------------
Texture2D    g_diffuseTexture : register(t0);
SamplerState g_diffuseSampler : register(s0);

Texture2D    g_specularTexture : register(t1);
SamplerState g_specularSampler : register(s1);

Texture2D    g_normalTexture : register(t2);
SamplerState g_normalSampler : register(s2);

Texture2D    g_depthTexture : register(t3);
SamplerState g_depthSampler : register(s3);

//--------------------------------------------------------------------------------------
// Input / Output structures
//--------------------------------------------------------------------------------------
struct PSInput
{
    float4 vPosition    : SV_POSITION;
    float2 vUV   : TEXCOORD0;
    //float2 vView : TEXCOORD1;
    float3 vViewRay     : TEXCOORD1;
};

struct PSOutput
{
    float4 finalColour : SV_TARGET0;
    float4 position    : SV_TARGET1;
};

//--------------------------------------------------------------------------------------
// Pixel Shader
//--------------------------------------------------------------------------------------
PSOutput main(PSInput Input)
{
    // sample from our MRT inputs
    float4 diffuse  = g_diffuseTexture.Sample(  g_diffuseSampler,  Input.vUV);
    float4 specular = g_specularTexture.Sample( g_specularSampler, Input.vUV);
    float3 normal   = g_normalTexture.Sample(   g_normalSampler,   Input.vUV).xyz; // TODO: any normal unpacking here
    float  depth    = g_depthTexture.Sample(    g_depthSampler,    Input.vUV).r;

    // reconstruct position
    float3 vPositionWorld;
    //vPositionWorld.z = -g_vDepthPlanes.y / (g_vDepthPlanes.x + depth);
#if 0
    vPositionWorld.xy = Input.vView.xy / g_fViewZ * vPositionWorld.z;
    
    //vPositionWorld.z += g_vEyeWorldPos.z;
#elif 0

    float4 viewPosH = mul(g_matInvProjection, float4(Input.vUV, depth, 1));
    vPositionWorld = viewPosH.xyz / viewPosH.w;

#else

    float linearDepth = g_vDepthPlanes.y / (depth - g_vDepthPlanes.x);
    vPositionWorld = Input.vViewRay * linearDepth;
/*

    //vPositionWorld.z += g_vEyeWorldPos.z;

    // Get x/w and y/w from the viewport position
    float x =      Input.vUV.x  * 2 - 1;
    float y = (1 - Input.vUV.y) * 2 - 1;
    float4 vProjectedPos = float4(x, y, depth, 1.0f);
    // Transform by the inverse projection matrix
    float4 vPositionVS = mul(vProjectedPos, g_matInvProjection);
    // Divide by w to get the view-space position
    vPositionWorld = vPositionVS.xyz / vPositionVS.w;
    */
#endif


    //vPositionWorld.xy += g_vEyeWorldPos.xy;

    // final colour
    float3 colour = diffuse.rgb;

    // diffuse
    float fDiffuse = saturate(dot(g_vLightDir, normal));
    colour.rgb *= (fDiffuse + g_fAmbient);

    // specular
    float3 vertexToEye = normalize(/*g_vEyeWorldPos.xyz*/ - vPositionWorld);

    #if 1 // Blinn–Phong (TODO: use a define, shared with SimplePixel.hlsl)
    float3 L = g_vLightDir; // nb. not negated. so presumably my light vector is wrong
    float3 halfVector = normalize(L + vertexToEye);
    float fSpecular = saturate(dot(normal, halfVector));
    #else // full Phong (reflect() is expensive)
    float3 lightReflect = normalize(reflect(-g_vLightDir, normal));
    float fSpecular = saturate(dot(vertexToEye, lightReflect));
    #endif

    colour.rgb += pow(fSpecular, specular.a) * specular.rgb;

    // final 
    //vPositionWorld.xy = 0;
    //vPositionWorld.z = depth;

    PSOutput ret;
    ret.finalColour = float4(colour, 1.0f); // or maybe: a = diffuse.a?
    ret.position = float4(vPositionWorld,0);
    return ret;
}
