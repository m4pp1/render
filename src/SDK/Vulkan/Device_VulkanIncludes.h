#pragma once
#include <glm/glm.hpp> // hopefully temp: just for UniformBuffer and PushConstants

#include "Abstractions/VulkanCommon.h" // may regret this, but it'll save a lot of forward tedium
#include "Abstractions/Image.h"
#include "Abstractions/ImageView.h"
#include "Abstractions/ImageSampler.h"
#include "Abstractions/Buffer.h"
#include "Abstractions/DescriptorSetLayout.h"
#include "Abstractions/DescriptorPool.h"
#include "Abstractions/DescriptorSet.h"

struct Vertex;

class Instance;
class WindowSurface;
class LogicalDevice;
class SwapChain;
class CommandPool;
class CommandBuffer;

struct Vertex
{
	glm::vec3 pos;
	//glm::vec3 colour;
	glm::vec2 texCoord;
};
