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

	// during material creation
	// slightly weird two stage setup, because DescriptorSetChain::Init() is given a pool to pull from
	DescriptorPool* Allocate(const DescriptorSetLayout* layout);
	void AddDescriptorSetsToPool(DescriptorPool* pool, const DescriptorSetChain& descriptorSetChain);

	void Free(DescriptorPool* pool, DescriptorSetChain& descriptorSetChain);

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

	// a single DesciptorPool, which will have a number of free descriptorSets
	struct PoolWithCount
	{
		DescriptorPool m_descriptorPool;
		std::list<VkDescriptorSet> m_used;
		size_t m_numSetsFree;
	};

	// a list of pools matching a Compatability (which can share a Layout)
	struct PoolList
	{
		PoolList(const Compatability::THash& hash, const Compatability& data)
			: m_compatHash(hash)
			, m_compatData(data)
		{
		}

		Compatability::THash m_compatHash;
		Compatability m_compatData;

		DescriptorSetLayout m_layout;
		DescriptorPool::PoolSizes m_layoutPoolSizes; // needed to create individual pools

		std::list<PoolWithCount> m_pools;
	};

	typedef std::map<Compatability::THash, PoolList*> THashToPoolMap;
	THashToPoolMap m_poolsByHash;

	PoolList* FindOrCreatePoolList(const Compatability::THash& hash, const Compatability& data);
	PoolWithCount* FindPoolWithCount(DescriptorPool* searchPool);
};
