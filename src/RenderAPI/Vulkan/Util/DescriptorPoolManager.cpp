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

	for (const std::pair<CompatabilityHashType, PoolList*>& pair : m_poolsByHash)
	{
		PoolList* poolList = pair.second;

		delete poolList;
	}

	m_poolsByHash.clear();
}

DescriptorSetLayout* DescriptorPoolManager::CreateLayout(const DescriptorSetLayout::Bindings& bindings, const ResourceName& resourceName, CompatabilityHashType* outPoolHash)
{
	// build Compatibility
	Compatability compat(bindings);
	CompatabilityHashType hash = Compatability::Hash(compat);

	// find (or create) a suitable pool list for it
	PoolList* poolList;

	THashToPoolMap::iterator iter = m_poolsByHash.find(hash);
	if (iter != m_poolsByHash.end())
		poolList = iter->second;
	else
	{
		poolList = new PoolList(hash, compat);
		m_poolsByHash[hash] = poolList;
	}

	// we could get rid of the outputs here and in FindOrCreatePool() if we had the layout also store the hash
	if (outPoolHash)
		*outPoolHash = hash;

	#ifdef DEBUG_USE_OBJECT_NAMES
	bool nameFound = false;
	for (const ResourceName& name : poolList->m_names)
		if (name.m_text == resourceName.m_text)
		{
			nameFound = true;
			break;
		}

	if (!nameFound)
		poolList->m_names.push_back(resourceName);

	char hashText[64];
	sprintf(hashText, "%08x !DescriptorSetLayout ", poolList->m_compatHash);

	std::string& fullName = poolList->m_fullName;
	fullName = hashText;

	for (const ResourceName& name : poolList->m_names)
	{
		fullName.append(name.m_text);
		fullName.append("|");
	}

	VulkanDebug::SetObjectName(VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT, (uint64_t)poolList->m_layout.Get(), fullName.c_str());
	#endif

	// return the layout (we can use as a handle)
	assert(poolList);
	return &poolList->m_layout;
}

DescriptorPool* DescriptorPoolManager::FindOrCreatePool(const DescriptorSetLayout* layout, const int forcedPoolSize, u32* outPoolHash)
{
	// find pool list for this layout (tbh the 'key' could probably be layout)
	PoolList* poolList = nullptr;
	for (const std::pair<CompatabilityHashType, PoolList*>& pair : m_poolsByHash)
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
	for (PoolList::Pool& poolWithCount : poolList->m_pools)
	{
		if (poolWithCount.m_numSetsFree)
		{
			// found one, abort
			return &poolWithCount.m_descriptorPool;
		}
	}

	//
	const int itemsPerPool = forcedPoolSize ? forcedPoolSize : ItemsPerPool;

	//
	LogicalDevice& logicalDevice = gVulkan.m_logicalDevice;
	VkDevice vkLogicalDevice = gVulkan.GetVkDevice();
	size_t numSwapIndex = gVulkan.m_swapChain.GetNum();

	// we didn't find a pool list with space, create one
	DescriptorSetLayout& dsl = poolList->m_layout;
	//dsl.Init(&logicalDevice, bindings, "plap"); // surely we should pass this in?

	poolList->m_pools.resize(poolList->m_pools.size() + 1);
	PoolList::Pool& pool = poolList->m_pools.back();
	DescriptorPool::PoolSizes& poolSizes = poolList->m_layoutPoolSizes;
	pool.m_descriptorPool.Init(vkLogicalDevice, poolSizes, itemsPerPool, (int)numSwapIndex, dsl); // TODO: check descriptor pool allocated with the 'free individual items' flag

	char objName[64];
	sprintf(objName, "%08x DescriptorPool", poolList->m_compatHash);
	VulkanDebug::SetObjectName(VK_OBJECT_TYPE_DESCRIPTOR_POOL, (uint64_t)pool.m_descriptorPool.Get(), objName);

	#ifdef DEBUG_USE_OBJECT_NAMES
	#endif

	// if pool size is forced, we know caller will perform tracking itself
	pool.m_numSetsFree = forcedPoolSize ? 0 : itemsPerPool; 
	pool.m_used.reserve(pool.m_numSetsFree);

	Log("DP init vk:%x (%s) for layout %s\n", pool.m_descriptorPool.Get(), poolList->GetName(), objName);

	return &pool.m_descriptorPool;
}

void DescriptorPoolManager::InitDescriptorSetChainFromGlobalPool(DescriptorSetChain& chain, const int setID, const char* name, const bool track)
{
	InitDescriptorSetChain(chain, gVulkan.m_descriptorSetLayout[setID], gVulkan.m_descriptorPool[setID], setID, name, track);
}

void DescriptorPoolManager::InitDescriptorSetChain(DescriptorSetChain& chain, const DescriptorSetLayout* layout, DescriptorPool* pool, const int setID, const char* name, const bool track)
{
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
	PoolList::Pool* poolWithCount = FindPoolWithCount(searchPool);
	assert(poolWithCount);

	// add the descriptor sets
	for (VkDescriptorSet set : descriptorSetChain.m_descriptorSets)
		poolWithCount->m_used.push_back(set);
	poolWithCount->m_numSetsFree--;
}

void DescriptorPoolManager::Untrack(const DescriptorSetChain& descriptorSetChain, DescriptorPool* pool)
{
	// find the 'pool with count' containing this pool
	PoolList::Pool* poolWithCount = FindPoolWithCount(pool);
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

DescriptorPoolManager::CompatabilityHashType DescriptorPoolManager::Compatability::Hash(const DescriptorPoolManager::Compatability& compatability)
{
	RollingCRC crc;

	for (const VkDescriptorSetLayoutBinding& binding : compatability.m_dslBindings.m_bindings)
	{
		// TODO: this could be far less restrictive
		crc.Add(binding); // pretty dodgy as this contains a pointer
	}

	return crc.Get();
}

DescriptorPoolManager::PoolList::Pool* DescriptorPoolManager::FindPoolWithCount(DescriptorPool* searchPool)
{
	// clunky search for now, use a better handle?
	for (const std::pair<CompatabilityHashType, PoolList*>& pair : m_poolsByHash)
	{
		for (PoolList::Pool& pool : pair.second->m_pools)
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
	#if 0
	Log("\nDescriptorPoolManager::DebugLog()\n");
	for (THashToPoolMap::const_iterator mapIter = m_poolsByHash.begin(); mapIter != m_poolsByHash.end(); ++mapIter) // rename to m_poolListsByHash?
	{
		const PoolList* poolList = mapIter->second;
		Log("PoolList %x\n", mapIter->first);

		for (std::list<PoolList::Pool>::const_iterator poolIter = poolList->m_pools.begin(); poolIter != poolList->m_pools.end(); ++poolIter)
		{
			Log("- Pool with %d free\n", poolIter->m_numSetsFree);
		}
	}
	#endif
}

//
//
//

DescriptorPoolManager::PoolList::PoolList(const CompatabilityHashType& hash, const Compatability& data)
	: m_compatHash(hash)
	, m_compatData(data)
{
	m_layout.Init(&gVulkan.m_logicalDevice, data.m_dslBindings, "plap");

	// create poolSizes
	int poolTypeCount[VK_DESCRIPTOR_TYPE_RANGE_SIZE] = { 0 };
	for (const VkDescriptorSetLayoutBinding& binding : data.m_dslBindings.m_bindings)
	{
		poolTypeCount[binding.descriptorType]++;
	}

	for (int i = 0; i < VK_DESCRIPTOR_TYPE_RANGE_SIZE; ++i)
	{
		if (poolTypeCount[i] > 0)
		{
			VkDescriptorPoolSize poolSize;
			poolSize.type = (VkDescriptorType)i;
			poolSize.descriptorCount = poolTypeCount[i];
			m_layoutPoolSizes.m_poolSizes.push_back(poolSize); // fairly filthy, we skip all the accessors and just add directly to the array
		}
	}
}

DescriptorPoolManager::PoolList::~PoolList()
{
	VkDevice vkLogicalDevice = gVulkan.GetVkDevice();

	for (Pool& pool : m_pools)
	{
		Log("DP done vk:%x\n", pool.m_descriptorPool.Get());

		assert(pool.m_used.size() == 0);
		pool.m_descriptorPool.Done(vkLogicalDevice);
	}

	m_pools.clear();
	m_layout.Done(vkLogicalDevice);
}