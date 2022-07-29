// build the hash, then either return a pool with space in or allocate a new pool

#pragma once
#include "stdafx.h"
#include "RenderAPI/Vulkan/Abstractions/DescriptorPool.h"
#include "RenderAPI/Vulkan/Abstractions/DescriptorSetChain.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"

class DescriptorPoolManager
{
public:
	typedef u32 CompatabilityHashType;

	void Init();
	void Done();

	// during pipeline creation (note this essentially crates the PoolList)
	DescriptorSetLayout* CreateLayout(const DescriptorSetLayout::Bindings& bindings, const ResourceName& resourceName, CompatabilityHashType* outPoolHash = nullptr);

	// [1] find/create a DescriptorPool given a layout
	//     note: if you pass a forcedPoolSize, then you can't use Track()/Untrack()
	DescriptorPool* FindOrCreatePool(const DescriptorSetLayout* layout, const int forcedPoolSize, CompatabilityHashType* outPoolHash = nullptr);

	// [2] DescriptorSetChain init (which allocates from the pool)
	// goal: we only call DescriptorSetChain.Init() here
	void InitDescriptorSetChainFromGlobalPool(DescriptorSetChain& chain, const int setID, const char* name, const bool track);
	void InitDescriptorSetChain(DescriptorSetChain& chain, const DescriptorSetLayout* layout, DescriptorPool* pool, const int setID, const char* name, const bool track);


	// [3] DescriptorSetChain done
	void DoneDesciptorSetChain(DescriptorSetChain& chain, DescriptorPool* pool, const bool track);

	void Tick();

private:
	void Track(const DescriptorSetChain& descriptorSetChain, DescriptorPool* pool);
	void Untrack(const DescriptorSetChain& descriptorSetChain, DescriptorPool* pool);

	// compatibility definiton, to match a request to a pool
	struct Compatability
	{
		Compatability(const DescriptorSetLayout::Bindings& bindings)
			: m_dslBindings(bindings)
		{
		}

		DescriptorSetLayout::Bindings	m_dslBindings;

		static CompatabilityHashType Hash(const Compatability& compatability);
	};

	// a list of pools matching a Compatability (which can share a Layout)
	struct PoolList // technically this is a struct holding a pool list
	{
		PoolList(const CompatabilityHashType& hash, const Compatability& data);
		~PoolList();

		CompatabilityHashType m_compatHash;
		Compatability m_compatData; // strictly: debug only

		#ifdef DEBUG_USE_OBJECT_NAMES
		std::vector<ResourceName> m_names;
		std::string m_fullName;
		const char* GetName() const { return m_fullName.c_str(); }
		#else
		const char* GetName() const { return "unnamed" };
		#endif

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

	typedef std::map<CompatabilityHashType, PoolList*> THashToPoolMap;
	THashToPoolMap m_poolsByHash;

	PoolList::Pool* FindPoolWithCount(DescriptorPool* searchPool);
};
