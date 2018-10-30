//#version 450
//#extension GL_ARB_separate_shader_objects : enable

struct PSInput
{
    float4 gl_Position;
    [[vk::location(0)]] float4 fragColor;
    [[vk::location(1)]] float2 fragTexCoord;
};

// binding,set
// set 1 is the Material set
[[vk::binding(1, 1)]] Texture2D diffuseTexture;
[[vk::binding(1, 1)]] sampler2D diffuseSampler;

//layout(set = 1, binding = 2) uniform sampler2D normalSampler;

struct PSOutput
{
    [[vk::location(0)]] float4 outColor;
};

PSOutput main(PSInput input)
{
    PSOutput output;

	//outColor = vec4(fragColor, 1.0);
    //outColor = vec4(fragTexCoord, 0.0, 1.0);
	output.outColor = input.fragColor * diffuseTexture.Sample(diffuseSampler, input.fragTexCoord);

    return output;
}
