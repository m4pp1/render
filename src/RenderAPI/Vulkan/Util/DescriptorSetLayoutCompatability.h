#pragma once
#include "stdafx.h"
#include "RenderAPI/Vulkan/Abstractions/DescriptorSetLayout.h"

// compatibility definiton, to match a request to a pool
struct DescriptorSetLayoutCompatability
{
	typedef u32 THash;

	DescriptorSetLayoutCompatability(const DescriptorSetLayout::Bindings& bindings)
		: m_dslBindings(bindings)
	{
	}

	DescriptorSetLayout::Bindings m_dslBindings;

	static THash Hash(const DescriptorSetLayoutCompatability& compatability);
};
