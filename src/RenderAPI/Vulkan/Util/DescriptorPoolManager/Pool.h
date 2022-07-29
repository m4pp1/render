#pragma once
#include "RenderAPI/Vulkan/Abstractions/DescriptorPool.h"

struct DSM_PoolList;

// a single DesciptorPool, which will have a number of free descriptorSets
struct DSM_Pool
{
	void Init(const DSM_PoolList& poolList, const size_t forcedPoolSize);
	void Done(VkDevice vkLogicalDevice);

	DescriptorPool m_descriptorPool;
	std::vector<VkDescriptorSet> m_used;
	size_t m_numSetsFree;
};
