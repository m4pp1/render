//--------------------------------------------------------------------------------------
// Globals
//--------------------------------------------------------------------------------------
cbuffer cbPerFrame : register(b0)
{
    float3      g_vLightDir             : packoffset(c0);
    float       g_fAmbient              : packoffset(c0.w);
    float2      g_vDepthPlanes          : packoffset(c1);
    float       g_fViewZ                : packoffset(c1.z);
    float4x4    g_matInvProjection      : packoffset(c2);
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
    float2 vUV          : TEXCOORD0;
    float3 vViewRay     : TEXCOORD1;
};

struct PSOutput
{
    float4 finalColour : SV_TARGET0;
    #ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
    float4 position    : SV_TARGET1;
    #endif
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
    float linearDepth = g_vDepthPlanes.y / (depth - g_vDepthPlanes.x);
    float3 vPositionView = Input.vViewRay * linearDepth;

    // final colour
    float3 colour = diffuse.rgb;

    // diffuse
    float fDiffuse = saturate(dot(g_vLightDir, normal));
    colour.rgb *= (fDiffuse + g_fAmbient);

    // specular
    float3 vertexToEye = normalize(-vPositionView);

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
    PSOutput ret;

    ret.finalColour = float4(colour, 1.0f); // or maybe: a = diffuse.a?

    #ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
    ret.position = float4(vPositionView,0);
    #endif

    return ret;
}
