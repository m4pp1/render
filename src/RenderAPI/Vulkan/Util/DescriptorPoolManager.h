// build the hash, then either return a pool with space in or allocate a new pool

#pragma once
#include "stdafx.h"
#include "RenderAPI/Vulkan/Abstractions/DescriptorPool.h"
#include "RenderAPI/Vulkan/Abstractions/DescriptorSetChain.h"

class DescriptorPoolManager
{
public:
	void Init();
	void Done();

	// during pipeline creation (note this essentially crates the PoolList)
	DescriptorSetLayout* CreateLayout(const DescriptorSetLayout::Bindings& bindings);

	// [1] find/create a DescriptorPool given a layout
	//     note: if you pass a forcedPoolSize, then you can't use Track()/Untrack()
	DescriptorPool* FindOrCreatePool(const DescriptorSetLayout* layout, const int forcedPoolSize = 0);

	// [2] DescriptorSetChain init (which allocates from the pool) << note: this will need to know which actual 
	// should hopefully replace all calls to DescriptorSetChain.Init()
	void InitDescriptorSetChain(DescriptorSetChain& chain, const DescriptorSetLayout* layout, DescriptorPool* pool, const int setID, const char* name);

	// [3] (opt) track the DescriptorSetChain
	void Track(DescriptorPool* pool, const DescriptorSetChain& descriptorSetChain);

	// [4] (opt) untrack the DescriptorSetChain
	void Untrack(DescriptorPool* pool, DescriptorSetChain& descriptorSetChain);

	// [5] DescriptorSetChain done
	void DoneDesciptorSetChain(DescriptorSetChain& chain, DescriptorPool* pool);

	void DebugLog();

private:
	// compatibility definiton, to match a request to a pool
	struct Compatability
	{
		Compatability(const DescriptorSetLayout::Bindings& bindings)
			: m_dslBindings(bindings)
		{
		}

		DescriptorSetLayout::Bindings	m_dslBindings;

		typedef u32 THash;
		static THash Hash(const Compatability& compatability);
	};

	// a list of pools matching a Compatability (which can share a Layout)
	struct PoolList // technically this is a struct holding a pool list
	{
		PoolList(const Compatability::THash& hash, const Compatability& data);
		~PoolList();

		Compatability::THash m_compatHash;
		Compatability m_compatData;

		DescriptorSetLayout m_layout;
		DescriptorPool::PoolSizes m_layoutPoolSizes; // needed to create individual pools

		// a single DesciptorPool, which will have a number of free descriptorSets
		struct Pool
		{
			DescriptorPool m_descriptorPool;
			std::vector<VkDescriptorSet> m_used;
			size_t m_numSetsFree;
		};

		std::list<Pool> m_pools;
	};

	typedef std::map<Compatability::THash, PoolList*> THashToPoolMap;
	THashToPoolMap m_poolsByHash;

	PoolList::Pool* FindPoolWithCount(DescriptorPool* searchPool);
};
