#include "stdafx.h"
#include "RenderAPI/Vulkan/Util/DescriptorPoolManager/Manager.h"
#include "RenderAPI/Vulkan/Util/DescriptorPoolManager/PoolList.h"
#include "RenderAPI/Vulkan/Abstractions/DeferredDestroy.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "System/Log.h"

//#define DEBUG_DSM_LOG_USAGE_ON_TICK

void DescriptorPoolManager::Init()
{
	assert(m_poolsByHash.size() == 0);
}

void DescriptorPoolManager::Done()
{
	LogicalDevice& logicalDevice = gVulkan.m_logicalDevice;
	VkDevice vkLogicalDevice = gVulkan.GetVkDevice();

	for (const std::pair<CompatabilityHashType, DSM_PoolList*>& pair : m_poolsByHash)
	{
		DSM_PoolList* poolList = pair.second;

		delete poolList;
	}

	m_poolsByHash.clear();
}

DescriptorSetLayout* DescriptorPoolManager::CreateLayout(const DescriptorSetLayout::Bindings& bindings, const ResourceName& resourceName, CompatabilityHashType* outPoolHash)
{
	// build Compatibility
	DescriptorSetLayoutCompatability compat(bindings);
	DescriptorSetLayoutCompatability::THash hash = DescriptorSetLayoutCompatability::Hash(compat);

	// find (or create) a suitable pool list for it
	DSM_PoolList* poolList;

	THashToPoolMap::iterator iter = m_poolsByHash.find(hash);
	if (iter != m_poolsByHash.end())
		poolList = iter->second;
	else
	{
		poolList = new DSM_PoolList(hash, compat);
		m_poolsByHash[hash] = poolList;
	}

	// we could get rid of the outputs here and in FindOrCreatePool() if we had the layout also store the hash
	if (outPoolHash)
		*outPoolHash = hash;

	poolList->AddName(resourceName);

	// return the layout (we can use as a handle)
	assert(poolList);
	return &poolList->m_layout;
}

DescriptorPool* DescriptorPoolManager::FindOrCreatePool(const DescriptorSetLayout* layout, const int forcedPoolSize, u32* outPoolHash)
{
	// find pool list for this layout (tbh the 'key' could probably be layout)
	DSM_PoolList* poolList = nullptr;
	for (const std::pair<CompatabilityHashType, DSM_PoolList*>& pair : m_poolsByHash)
	{
		if (&pair.second->m_layout == layout)
		{
			poolList = pair.second;
			break;
		}
	}
	assert(poolList);

	if (outPoolHash)
		*outPoolHash = poolList->m_compatHash;

	// search pool list for a pool with sufficient space
	for (DSM_Pool& poolWithCount : poolList->m_pools)
	{
		if (poolWithCount.m_numSetsFree)
		{
			// found one, abort
			return &poolWithCount.m_descriptorPool;
		}
	}

	// we didn't find a pool list with space, create one
	poolList->m_pools.resize(poolList->m_pools.size() + 1);
	DSM_Pool& pool = poolList->m_pools.back();
	pool.Init(*poolList, forcedPoolSize);

	return &pool.m_descriptorPool;
}

void DescriptorPoolManager::InitDescriptorSetChainFromGlobalPool(DescriptorSetChain& chain, const int setID, const char* name, const bool track)
{
	InitDescriptorSetChain(chain, gVulkan.m_descriptorSetLayout[setID], gVulkan.m_descriptorPool[setID], setID, name, track);
}

void DescriptorPoolManager::InitDescriptorSetChain(DescriptorSetChain& chain, const DescriptorSetLayout* layout, DescriptorPool* pool, const int setID, const char* name, const bool track)
{
	// ensure DeferredDestroy structs have enough space to store data for the chain
	// (ie. fail early, otherwise we'll fail in DeferredDestroy::Destroy(VkDescriptorPool vkDescriptorPool, ...)
	assert(gVulkan.m_swapChain.GetNum() <= DeferredDestroy::Data::DescriptorSetParams::MaxDescriptorSets);

	// TODO: sanity check layout again pool layout? (requires knowing the PoolList which holds this pool - FindPoolWithCount() is the closest we have)
	chain.Init(
		&gVulkan.m_logicalDevice,
		layout->Get(),
		pool->Get(),
		setID,
		gVulkan.m_swapChain.GetNum(),
		name);

	if (track)
		Track(chain, pool);
}

void DescriptorPoolManager::Track(const DescriptorSetChain& descriptorSetChain, DescriptorPool* searchPool)
{
	DSM_Pool* poolWithCount = FindPoolWithCount(searchPool);
	assert(poolWithCount);

	// add the descriptor sets
	for (VkDescriptorSet set : descriptorSetChain.m_descriptorSets)
		poolWithCount->m_used.push_back(set);
	poolWithCount->m_numSetsFree--;
}

void DescriptorPoolManager::Untrack(const DescriptorSetChain& descriptorSetChain, DescriptorPool* pool)
{
	// find the 'pool with count' containing this pool
	DSM_Pool* poolWithCount = FindPoolWithCount(pool);
	assert(poolWithCount);

	// remove all the descriptor sets
	std::vector<VkDescriptorSet>& used = poolWithCount->m_used;
	for (VkDescriptorSet set : descriptorSetChain.m_descriptorSets)
	{
		std::vector<VkDescriptorSet>::iterator iter = std::find(used.begin(), used.end(), set);
		assert(iter != used.end());
		used.erase(iter); // TODO: swap with end element would be faster
	}
	poolWithCount->m_numSetsFree++;
}

void DescriptorPoolManager::DoneDesciptorSetChain(DescriptorSetChain& chain, DescriptorPool* pool, const bool track)
{
	if (track)
		Untrack(chain, pool);

	// release the chain
	chain.Done(&gVulkan.m_logicalDevice, pool->Get());
}

DSM_Pool* DescriptorPoolManager::FindPoolWithCount(DescriptorPool* searchPool)
{
	// clunky search for now, use a better handle?
	for (const std::pair<CompatabilityHashType, DSM_PoolList*>& pair : m_poolsByHash)
	{
		for (DSM_Pool& pool : pair.second->m_pools)
		{
			if (&pool.m_descriptorPool == searchPool)
			{
				return &pool;
			}
		}
	}

	return nullptr;
}

void DescriptorPoolManager::Tick()
{
	#ifdef DEBUG_DSM_LOG_USAGE_ON_TICK
	Log("\nDescriptorPoolManager::DebugLog()\n");
	for (THashToPoolMap::const_iterator mapIter = m_poolsByHash.begin(); mapIter != m_poolsByHash.end(); ++mapIter) // rename to m_poolListsByHash?
	{
		const DSM_PoolList* poolList = mapIter->second;
		Log("PoolList %x\n", mapIter->first);

		for (std::list<DSM_Pool>::const_iterator poolIter = poolList->m_pools.begin(); poolIter != poolList->m_pools.end(); ++poolIter)
		{
			Log("- Pool with %d free\n", poolIter->m_numSetsFree);
		}
	}
	#endif
}
