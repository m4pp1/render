#pragma once
#include "stdafx.h"
#include "RenderAPI/Vulkan/Util/DescriptorPoolManager/PoolList.h"
#include "RenderAPI/Vulkan/Abstractions/DescriptorSetChain.h"
#include "RenderAPI/Vulkan/Util/DescriptorSetLayoutCompatability.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"

class DescriptorPoolManager
{
public:
	typedef DescriptorSetLayoutCompatability::THash CompatabilityHashType;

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

	typedef std::map<CompatabilityHashType, DSM_PoolList*> THashToPoolMap;
	THashToPoolMap m_poolsByHash;

	DSM_Pool* FindPoolWithCount(DescriptorPool* searchPool);
};
