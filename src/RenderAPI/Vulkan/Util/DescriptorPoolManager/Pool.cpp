#include "stdafx.h"
#include "RenderAPI/Vulkan/Util/DescriptorPoolManager/Pool.h"
#include "RenderAPI/Vulkan/Util/DescriptorPoolManager/PoolList.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "System/Log.h"

constexpr size_t ItemsPerPool = 64;

void DSM_Pool::Init(const DSM_PoolList& poolList, const size_t forcedPoolSize)
{
	LogicalDevice& logicalDevice = gVulkan.m_logicalDevice;
	VkDevice vkLogicalDevice = gVulkan.GetVkDevice();
	size_t numSwapIndex = gVulkan.m_swapChain.GetNum();

	const int itemsPerPool = forcedPoolSize ? (int)forcedPoolSize : ItemsPerPool;

	const DescriptorPool::PoolSizes& poolSizes = poolList.m_layoutPoolSizes;
	m_descriptorPool.Init(vkLogicalDevice, poolSizes, itemsPerPool, (int)numSwapIndex, poolList.m_layout); // TODO: check descriptor pool allocated with the 'free individual items' flag

	char objName[64];
	sprintf(objName, "%08x DescriptorPool", poolList.m_compatHash);
	VulkanDebug::SetObjectName(VK_OBJECT_TYPE_DESCRIPTOR_POOL, (uint64_t)m_descriptorPool.Get(), objName);

	// if pool size is forced, we know caller will perform tracking itself
	m_numSetsFree = forcedPoolSize ? 0 : itemsPerPool;
	m_used.reserve(m_numSetsFree);

	Log("DP init vk:%x (%s) for layout %s (forcedPoolSize=%d itemsPerPool=%d)\n",
		m_descriptorPool.Get(), poolList.GetName(), objName, forcedPoolSize, itemsPerPool);
}


void DSM_Pool::Done(VkDevice vkLogicalDevice)
{
	Log("DP done vk:%x\n", m_descriptorPool.Get());

	assert(m_used.size() == 0);
	m_descriptorPool.Done(vkLogicalDevice);
}
