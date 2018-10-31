//#version 450
//#extension GL_ARB_separate_shader_objects : enable

struct PSInput
{
    float4 gl_Position;
    [[vk::location(0)]] float4 fragColor;
    [[vk::location(1)]] float2 fragTexCoord;

#if defined(LIGHTING) || defined(USE_POSITION_AS_NORMAL)
    [[vk::location(2)]] float3 vNormal      : NORMAL;
#ifdef HAS_TANGENTS
    [[vk::location(3)]] float3 vBiNormal    : BINORMAL;
    [[vk::location(4)]] float3 vTangent     : TANGENT;
#endif
#endif
};

// binding,set
// set 1 is the Material set (ie. MaterialDescriptorSetBinding_FragDiffuseTexture, DescriptorSet_Material)
[[vk::binding(1, 1)]] Texture2D diffuseTexture;
[[vk::binding(1, 1)]] sampler2D diffuseSampler;

//layout(set = 1, binding = 2) uniform sampler2D normalSampler;

// >> lighting
struct LightData
{
    float3      m_vLightPosDir;
    float       m_fLightInvRadiusSquare;

    float3      m_vLightColour;
    float       m_fPadding2;
};

// binding,set
// we'll put this in set 0, it should move to set 2 (ie. GlobalDescriptorSetBinding_Lighting, DescriptorSet_Global)
[[vk::binding(1, 0)]] cbuffer cbLighting : register(b3)
{
    float2      g_vDepthPlanes;
    float2      g_specPowerRange;

    float3      g_vAmbient;
    float       g_fPadding1;

    LightData   g_lights[4];
};
// <<

struct PSOutput
{
    [[vk::location(0)]] float4 outColor;
};

float3 ApplyLighting(
    float3 vNormalView,
    float3 vDiffuseColour)
{
    float3 vColour = vDiffuseColour;
    float3 vLightDirView = g_lights[0].m_vLightPosDir;

    float fDiffuse = saturate(dot(vLightDirView, vNormalView));
    vColour *= fDiffuse;

    return vColour;
}

PSOutput main(PSInput Input)
{
    PSOutput Output;

    float4 colour;
    //vDiffuseColour = vec4(fragColor, 1.0);
    //vDiffuseColour = vec4(fragTexCoord, 0.0, 1.0);
    colour = Input.fragColor * diffuseTexture.Sample(diffuseSampler, Input.fragTexCoord);

#ifdef LIGHTING
    float3 vNormalView = Input.vNormal;
    colour.rgb = ApplyLighting(vNormalView, colour.rgb);
#endif

    Output.outColor = colour;

    return Output;
}
