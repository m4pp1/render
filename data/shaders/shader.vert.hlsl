//#version 450
//#extension GL_ARB_separate_shader_objects : enable
//#extension GL_GOOGLE_include_directive : enable

struct VSInput
{
    // for localtion indices, see EVulkanLocation in VulkanVertexLayout.h
    [[vk::location(0)]]  float3 position : POSITION;
    #ifdef VERTEX_COLOURS
    [[vk::location(8)]]  float4 inColor  : COLOR;
    #endif
    [[vk::location(12)]] float2 texCoord : TEXCOORD0;
};

[[vk::push_constant]] cbuffer pc
{
	row_major float4x4 model; // nb. matrices all need row_major, might be simpler just to use column major and tranpose everything, per dx11 path
};

// binding,set
// set 0 is the Global set
[[vk::binding(0,0)]] cbuffer ubo
{
	row_major float4x4 view;
    row_major float4x4 proj;
};

struct VSOutput
{
    float4 gl_Position : SV_POSITION;
    [[vk::location(0)]] float4 fragColor;
    [[vk::location(1)]] float2 fragTexCoord;
};

VSOutput main(VSInput input)
{
    VSOutput output;
    
    float4x4 model = model;

#ifdef NO_WORLD_VIEW_PROJECTION_TRANSFORM
    float4x4 fix =
	{
		float4(1,0,0,0),
		float4(0,-1,0,0),
		float4(0,0,1,0),
		float4(0,0,0,1)
	};

    output.gl_Position = fix * float4(input.position, 1.0);
#else
	output.gl_Position = (proj) * (view) * model * float4(input.position, 1.0);
#endif

#ifdef VERTEX_COLOURS
	output.fragColor = input.inColor;
#else
    output.fragColor = float4(1,1,1,1);
#endif

    output.fragTexCoord = input.texCoord;

    return output;
}
