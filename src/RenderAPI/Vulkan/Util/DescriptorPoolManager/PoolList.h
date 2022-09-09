#pragma once
#include "stdafx.h"
#include "RenderAPI/Vulkan/Util/DescriptorPoolManager/Pool.h"
#include "RenderAPI/Vulkan/Util/DescriptorSetLayoutCompatability.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"

// list of pools matching a Compatability (which can therefore share a Layout)
struct DSM_PoolList
{
	DSM_PoolList(const DescriptorSetLayoutCompatability::THash& hash, const DescriptorSetLayoutCompatability& data);
	~DSM_PoolList();

	DescriptorSetLayoutCompatability::THash m_compatHash;
	DescriptorSetLayoutCompatability m_compatData; // strictly: debug only

	#ifdef DEBUG_USE_OBJECT_NAMES
	void AddName(const ResourceName& resourceName);
	std::vector<ResourceName> m_names;
	std::string m_fullName;
	const char* GetName() const { return m_fullName.c_str(); }
	#else
	void AddName(const ResourceName& resourceName) {}
	const char* GetName() const { return "unnamed"; };
	#endif

	DescriptorSetLayout m_layout;
	DescriptorPool::PoolSizes m_layoutPoolSizes; // needed to create individual pools

	std::list<DSM_Pool> m_pools;
};
