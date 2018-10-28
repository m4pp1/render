#version 450
#extension GL_ARB_separate_shader_objects : enable

#define MODEL_MATRIX_IN_PUSH_CONSTANTS

out gl_PerVertex
{
	vec4 gl_Position;
};

// for localtion indices, see EVulkanLocation in VulkanVertexLayout.h
layout(location = 0) in vec3 inPosition;
//layout(location = 1) in vec3 inColor;
//layout(location = 2) in vec2 inTexCoord;
layout(location = 16) in vec2 inTexCoord;

layout(location = 0) out vec3 fragColor;
layout(location = 1) out vec2 fragTexCoord;

#ifdef MODEL_MATRIX_IN_PUSH_CONSTANTS
layout(push_constant) uniform pushConstants
{
	mat4 model;
} pc;
#endif

// set 0 is the Global set
layout(set = 0, binding = 0) uniform UniformBufferObject
{
#ifdef MODEL_MATRIX_IN_PUSH_CONSTANTS
#else
	mat4 model;
#endif
	mat4 view;
	mat4 proj;
} ubo;

void main()
{
#ifdef MODEL_MATRIX_IN_PUSH_CONSTANTS
	mat4 model = pc.model;
#else
	mat4 model = ubo.model;
#endif

	gl_Position = ubo.proj * ubo.view * model * vec4(inPosition, 1.0);
	fragColor = vec3(1,1,1);//inColor;
	fragTexCoord = inTexCoord;
}
