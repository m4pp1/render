#include "stdafx.h"
#include "RenderAPI/Vulkan/Util/DescriptorPoolManager.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "System/crc32.h"
#include "System/Log.h"

constexpr size_t ItemsPerPool = 64;

void DescriptorPoolManager::Init()
{
	assert(m_poolsByHash.size() == 0);
}

void DescriptorPoolManager::Done()
{
	LogicalDevice& logicalDevice = gVulkan.m_logicalDevice;
	VkDevice vkLogicalDevice = gVulkan.GetVkDevice();

	for (const std::pair<Compatability::THash, PoolList*>& pair : m_poolsByHash)
	{
		PoolList* poolList = pair.second;

		for (PoolWithCount& pool : poolList->m_pools)
		{
			Log("DP done %x\n", pool.m_descriptorPool.Get());

			assert(pool.m_used.size() == 0);
			pool.m_descriptorPool.Done(vkLogicalDevice);
		}

		poolList->m_pools.clear();
		poolList->m_layout.Done(vkLogicalDevice);
	}

	m_poolsByHash.clear();
}

DescriptorPool* DescriptorPoolManager::Allocate(
	const DescriptorPool::PoolSizes& poolSizes,
	const DescriptorSetLayout::Bindings& bindings)
{
	LogicalDevice& logicalDevice = gVulkan.m_logicalDevice;
	VkDevice vkLogicalDevice = gVulkan.GetVkDevice();
	size_t numSwapIndex = gVulkan.m_swapChain.GetNum();

	// build Compatibility
	Compatability compat(poolSizes, bindings);
	Compatability::THash hash = Compatability::Hash(compat);

	// find (or create) a suitable pool list for it
	PoolList* poolList = FindOrCreatePoolList(hash, compat);

	// search pool list for a pool with sufficient space
	for (PoolWithCount& poolWithCount : poolList->m_pools)
	{
		if (poolWithCount.m_numSetsFree)
		{
			// found one, abort
			return &poolWithCount.m_descriptorPool;
		}
	}

	// we didn't find a pool list with space, create one
	DescriptorSetLayout& dsl = poolList->m_layout;
	dsl.Init(&logicalDevice, bindings, "plap"); // surely we should pass this in?

	char objName[256];
	sprintf(objName, "HASH_%x-dsl", hash);
	VulkanDebug::SetObjectName(VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT, (uint64_t)dsl.Get(), objName);

	poolList->m_pools.resize(poolList->m_pools.size() + 1);
	PoolWithCount& pool = poolList->m_pools.back();
	pool.m_descriptorPool.Init(vkLogicalDevice, poolSizes, ItemsPerPool, (int)numSwapIndex, dsl); // TODO: check descriptor pool allocated with the 'free individual items' flag
	pool.m_numSetsFree = ItemsPerPool;

	Log("DP init %x %s\n", pool.m_descriptorPool.Get(), objName);

	return &pool.m_descriptorPool;
}

void DescriptorPoolManager::AddDescriptorSetsToPool(DescriptorPool* searchPool, const DescriptorSetChain& descriptorSetChain)
{
	PoolWithCount* poolWithCount = FindPoolWithCount(searchPool);
	assert(poolWithCount);

	// add the descriptor sets
	for (VkDescriptorSet set : descriptorSetChain.m_descriptorSets)
		poolWithCount->m_used.push_back(set);
	poolWithCount->m_numSetsFree--;
}

void DescriptorPoolManager::Free(DescriptorPool* pool, DescriptorSetChain& descriptorSetChain)
{
	// find the 'pool with count' containing this pool
	PoolWithCount* poolWithCount = FindPoolWithCount(pool);
	assert(poolWithCount);

	// remove all the descriptor sets
	std::list<VkDescriptorSet>& used = poolWithCount->m_used;
	for (VkDescriptorSet set : descriptorSetChain.m_descriptorSets)
	{
		std::list<VkDescriptorSet>::iterator iter = std::find(used.begin(), used.end(), set);
		assert(iter != used.end());
		used.erase(iter);
	}
	poolWithCount->m_numSetsFree++;

	// release the chain
	descriptorSetChain.Done(&gVulkan.m_logicalDevice, pool->Get());
}

DescriptorPoolManager::Compatability::THash DescriptorPoolManager::Compatability::Hash(const DescriptorPoolManager::Compatability& compatability)
{
	RollingCRC crc;

	for (VkDescriptorPoolSize poolSize : compatability.m_poolSizes.m_poolSizes)
		crc.Add(poolSize);

	for (const VkDescriptorSetLayoutBinding& binding : compatability.m_dslBindings.m_bindings)
	{
		crc.Add(binding); // pretty dodgy as this contains a pointer
	}

	return crc.Get();
}

DescriptorPoolManager::PoolList* DescriptorPoolManager::FindOrCreatePoolList(const Compatability::THash& hash, const Compatability& data)
{
	PoolList* poolList;

	THashToPoolMap::iterator iter = m_poolsByHash.find(hash);
	if (iter != m_poolsByHash.end())
		poolList = iter->second;
	else
	{
		poolList = new PoolList(hash, data);
		m_poolsByHash[hash] = poolList;
	}

	return poolList;
}

DescriptorPoolManager::PoolWithCount* DescriptorPoolManager::FindPoolWithCount(DescriptorPool* searchPool)
{
	// clunky search for now, use a better handle?
	for (const std::pair<Compatability::THash, PoolList*>& pair : m_poolsByHash)
	{
		for (PoolWithCount& pool : pair.second->m_pools)
		{
			if (&pool.m_descriptorPool == searchPool)
			{
				return &pool;
			}
		}
	}

	return nullptr;
}
