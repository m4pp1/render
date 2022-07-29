#include "stdafx.h"
#include "RenderAPI/Vulkan/Util/DescriptorSetLayoutCompatability.h"
#include "System/crc32.h"

DescriptorSetLayoutCompatability::THash DescriptorSetLayoutCompatability::Hash(const DescriptorSetLayoutCompatability& compatability)
{
	RollingCRC crc;

	// TODO: rework 
	// - this is fairly terrible, we're literally comparing the bindings
	//   the rules are far more flexible than this, iirc it's more about pool sizes than the literal bindings
	// - probably this code could move into DSL itself, or DSL::Bindings
	// - also ideally we'd *store* the hash value in the DSL/bindings as this cleans up the 'outPoolHash' params in DescriptorPoolManager
	for (const VkDescriptorSetLayoutBinding& binding : compatability.m_dslBindings.m_bindings)
	{
		// TODO: this could be far less restrictive
		crc.Add(binding); // pretty dodgy as this contains a pointer
	}

	return crc.Get();
}
