#include "stdafx.h"
#include "RenderAPI/Vulkan/Util/DescriptorPoolManager/PoolList.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "System/Log.h"

DSM_PoolList::DSM_PoolList(const DescriptorSetLayoutCompatability::THash& hash, const DescriptorSetLayoutCompatability& data)
	: m_compatHash(hash)
	, m_compatData(data)
{
	m_layout.Init(&gVulkan.m_logicalDevice, data.m_dslBindings, "temp"); // name will be overwritten later

	// create poolSizes
	int poolTypeCount[VK_DESCRIPTOR_TYPE_RANGE_SIZE] = { 0 };
	for (const VkDescriptorSetLayoutBinding& binding : data.m_dslBindings.m_bindings)
	{
		assert(binding.descriptorCount == 1);
		poolTypeCount[binding.descriptorType]++; // should this be += "binding.descriptorCount"? (yes)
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

DSM_PoolList::~DSM_PoolList()
{
	VkDevice vkLogicalDevice = gVulkan.GetVkDevice();

	for (DSM_Pool& pool : m_pools)
		pool.Done(vkLogicalDevice);

	m_pools.clear();
	m_layout.Done(vkLogicalDevice);
}

#ifdef DEBUG_USE_OBJECT_NAMES
void DSM_PoolList::AddName(const ResourceName& resourceName)
{
	bool nameFound = false;
	for (const ResourceName& name : m_names)
		if (name.m_text == resourceName.m_text)
		{
			nameFound = true;
			break;
		}

	if (!nameFound)
		m_names.push_back(resourceName);

	char hashText[64];
	sprintf(hashText, "%08x !DescriptorSetLayout ", m_compatHash);

	m_fullName = hashText;

	for (const ResourceName& name : m_names)
	{
		m_fullName.append(name.m_text);
		m_fullName.append("|");
	}

	VulkanDebug::SetObjectName(VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT, (uint64_t)m_layout.Get(), m_fullName.c_str());
}
#endif
