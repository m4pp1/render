//#version 450
//#extension GL_ARB_separate_shader_objects : enable
//#extension GL_GOOGLE_include_directive : enable

// this is weird. i'll go further; i hate this
#if defined(HAS_TANGENTS_AND_BINORMALS)
#define HAS_TANGENTS
#define HAS_BINORMALS
#endif

struct VSInput
{
    // for localtion indices, see EVulkanLocation in VulkanVertexLayout.h
    [[vk::location(0)]]  float3 position    : POSITION;

    #ifdef LIGHTING
    [[vk::location(1)]]  float3 vNormal     : NORMAL;
    #ifdef HAS_BINORMALS
    [[vk::location(2)]]  float3 vBiNormal   : BINORMAL;
    #endif
    #ifdef HAS_TANGENTS
    [[vk::location(3)]]  float3 vTangent    : TANGENT;
    #endif
    #endif

    #ifdef VERTEX_COLOURS
    [[vk::location(8)]]  float4 inColor     : COLOR;
    #endif

    #ifdef HAS_UV_CHANNEL_0
    [[vk::location(12)]] float2 vTexCoord0  : TEXCOORD0;
    #endif

    #ifdef HAS_UV_CHANNEL_1
    [[vk::location(13)]] float2 vTexCoord1  : TEXCOORD1;
    #endif

};

[[vk::push_constant]] cbuffer pc
{
	row_major float4x4 model; // nb. matrices all need row_major, might be simpler just to use column major and tranpose everything, per dx11 path
};

// binding,set
// set 0 is the Global set (ie. GlobalDescriptorSetBinding_VertGlobalUniforms, DescriptorSet_Global)
[[vk::binding(0,0)]] cbuffer ubo
{
	row_major float4x4 view;
    row_major float4x4 proj;
};

struct VSOutput
{
    float4 gl_Position : SV_POSITION;
    [[vk::location(0)]] float4 fragColor;

    #ifdef HAS_UV_CHANNEL_0
    [[vk::location(12)]] float2 vTexCoord0  : TEXCOORD0;
    #endif

    #ifdef HAS_UV_CHANNEL_1
    [[vk::location(13)]] float2 vTexCoord1  : TEXCOORD1;
    #endif

    #if defined(LIGHTING) || defined(USE_POSITION_AS_NORMAL)
    [[vk::location(2)]] float3 vNormal      : NORMAL;
    #ifdef HAS_TANGENTS
    [[vk::location(3)]] float3 vBiNormal    : BINORMAL;
    [[vk::location(4)]] float3 vTangent     : TANGENT;
    #endif
    #endif

    #if defined(LIGHTING)
    [[vk::location(5)]] float3 vPositionView : TEXCOORD3;
    #endif
};

VSOutput main(VSInput Input)
{
    VSOutput Output;
    
    float4x4 model = model;

#ifdef NO_WORLD_VIEW_PROJECTION_TRANSFORM
    float4x4 fix =
	{
		float4(1,0,0,0),
		float4(0,-1,0,0),
		float4(0,0,1,0),
		float4(0,0,0,1)
	};

    Output.gl_Position = fix * float4(Input.position, 1.0);
#else
	Output.gl_Position = (proj) * (view) * model * float4(Input.position, 1.0);
#endif

#ifdef VERTEX_COLOURS
	Output.fragColor = Input.inColor;
#else
    Output.fragColor = float4(1,1,1,1);
#endif

#ifdef HAS_UV_CHANNEL_0
    Output.vTexCoord0 = Input.vTexCoord0;
#endif

#ifdef HAS_UV_CHANNEL_1
    Output.vTexCoord1 = Input.vTexCoord1;
#endif

    float4x4 xform = view * model; // is order reversed?

#if defined(LIGHTING)
    Output.vPositionView = mul(Input.position, xform).xyz;
#endif

#ifdef LIGHTING
    float3 vNormal = Input.vNormal;
    #ifdef HAS_TANGENTS
    float3 vTangent = Input.vTangent;
    #endif
    #ifdef HAS_BINORMALS
    float3 vBiNormal = Input.vBiNormal;
    #endif

    #ifdef UNSIGNED_NORMAL_ETC
    vNormal   = (vNormal   * 2.0f) - 1.0f;
    #ifdef HAS_TANGENTS
    vTangent  = (vTangent  * 2.0f) - 1.0f;
    #endif
    #ifdef HAS_BINORMALS
    vBiNormal = (vBiNormal * 2.0f) - 1.0f;
    #endif
    #endif

    #if defined(HAS_TANGENTS) && !defined(HAS_BINORMALS)
    float3 vBiNormal = normalize(cross(vNormal, vTangent));
    #endif

    Output.vNormal   = normalize(mul(vNormal,   xform)); // need normalize() in case of world matrix having scale in (TODO: probably we should move this to PS anyway due to lerping inaccuracies)
    #ifdef HAS_TANGENTS
    Output.vBiNormal = normalize(mul(vBiNormal, xform));
    Output.vTangent  = normalize(mul(vTangent,  xform));
    #endif
#elif defined(USE_POSITION_AS_NORMAL)
    Output.vNormal   = normalize(mul(Input.vPosition, xform));
#endif

    return Output;
}
