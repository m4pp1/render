#include "stdafx.h"
#include "Alloc.h"
#include "System/Log.h"

Allocator* g_alloc;

const VkMemoryPropertyFlags Allocator::m_memoryTypeFlags[num_allocType] =
{
    VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,										// MemoryType_Device
    VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,	// MemoryType_Staging
};

void Allocator::Init(const VkPhysicalDevice vkPhysicalDevice, const VkDevice vkDevice)
{
    m_vkDevice = vkDevice;

    // create the heaps
    VkPhysicalDeviceMemoryProperties memProperties;
    vkGetPhysicalDeviceMemoryProperties(vkPhysicalDevice, &memProperties);

    m_heaps.reserve(memProperties.memoryHeapCount);
    for (uint32_t heapIndex = 0; heapIndex < memProperties.memoryHeapCount; ++heapIndex)
    {
        const VkMemoryHeap& heapIn = memProperties.memoryHeaps[heapIndex];
        Heap heapOut;

        heapOut.m_used = 0;
        heapOut.m_size = heapIn.size;
        heapOut.m_flags = heapIn.flags;

        m_heaps.push_back(heapOut);
    }

    // create the memory types
    for (int allocType = 0; allocType < num_allocType; ++allocType)
    {
        VkMemoryPropertyFlags wantPropertyFlags = m_memoryTypeFlags[allocType];

        // find a memType which matches our needs
        const uint32_t Invalid = (uint32_t)-1;
        uint32_t foundMemTypeIndex = Invalid;
        uint32_t foundMemTypeMask = 0;
        for (uint32_t memTypeIndex = 0; memTypeIndex < memProperties.memoryTypeCount; ++memTypeIndex)
        {
            const VkMemoryType& memType = memProperties.memoryTypes[memTypeIndex];

#if 1 // previous logic didn't match anything on android. TODO: in the case we hit multiple ones, we probably want to find the closest match (fewest other bits set)
            if ((memType.propertyFlags & wantPropertyFlags) == wantPropertyFlags)
#else // first pass logic
            if (memType.propertyFlags == wantPropertyFlags)
#endif
            {
                foundMemTypeIndex = memTypeIndex;
                foundMemTypeMask |= (1 << memTypeIndex);
                break; // for me both 7 and 8 have the same propertyFlags and heapIndex, yet it's insistent we use the first
            }
        }

        if (foundMemTypeIndex != Invalid)
        {
            const VkMemoryType& memTypeIn = memProperties.memoryTypes[foundMemTypeIndex];
            MemType& memTypeOut = m_memType[allocType];

            memTypeOut.m_flags = memTypeIn.propertyFlags;
            memTypeOut.m_heap = &m_heaps[memTypeIn.heapIndex];
            memTypeOut.m_vulkanMemTypeIndex = foundMemTypeIndex;
            memTypeOut.m_vulkanMemTypeMask = foundMemTypeMask;
        }
        else
        {
            assertm(false, "failed to find VkMemoryType for AllocType %d", allocType);
        }
    }

    g_alloc = this;
}

void Allocator::Done()
{
    g_alloc = nullptr;
}

void Allocator::GetMemStats(MemStats& memStats) const
{
    for (int i = 0; i < num_allocType; ++i)
        memStats.m_used[i] = m_heaps[i].m_used;
}

VkDeviceMemory Allocator::Alloc(const VkMemoryRequirements& memRequirements, HeapType allocType, const char* name)
{
    const MemType* memType = &m_memType[allocType];
    assertm(memRequirements.memoryTypeBits & memType->m_vulkanMemTypeMask, "chosen MemType not suitable for allocation");

    VkMemoryAllocateInfo allocInfo = {};
    allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.allocationSize = memRequirements.size;
    allocInfo.memoryTypeIndex = memType->m_vulkanMemTypeIndex;//PhysicalDevice::FindMemoryType(m_vkPhysicalDevice, memRequirements.memoryTypeBits, properties);

    VkDeviceMemory memory;
    if (vkAllocateMemory(m_vkDevice, &allocInfo, nullptr, &memory) != VK_SUCCESS)
    {
        #ifdef VULKAN_ALLOCATOR_TRACKING
        Log("OOM in heap for allocType %d, dumping heap\'s allocations:\n", allocType);
        for (std::pair<VkDeviceMemory, AllocData> pair : m_memoryToHeap)
        {
            if (pair.second.m_heap == memType->m_heap)
                Log("%p: %d (%s)\n", pair.first, pair.second.m_size, pair.second.m_name);
        }
        #endif

        assertm(false, "exhausted memory in pool with allocating %lld bytes of allocType %d. curr=%lld, size=%lld", memRequirements.size, allocType, memType->m_heap->m_used, memType->m_heap->m_size);
        return (VkDeviceMemory)nullptr; // HACK: cast
    }

    memType->m_heap->m_used += memRequirements.size; // resultant padding not included :(

    #ifdef VULKAN_ALLOCATOR_TRACKING
    AllocData data;
    strcpy_s(data.m_name, name);
    data.m_heap = memType->m_heap;
    data.m_size = memRequirements.size;
    m_memoryToHeap[memory] = data;
    #endif

    return memory;
}

void Allocator::Free(VkDeviceMemory vkMemory)
{
    #ifdef VULKAN_ALLOCATOR_TRACKING
    TMemoryToAlloc::iterator iter = m_memoryToHeap.find(vkMemory);
    assertm(iter != m_memoryToHeap.end(), "attempted to free unknown pointer");
    AllocData data = iter->second;
    m_memoryToHeap.erase(iter);

    data.m_heap->m_used -= data.m_size;
    #endif

    vkFreeMemory(m_vkDevice, vkMemory, nullptr);
}
