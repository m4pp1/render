#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"

#ifdef _DEBUG // TODO: move macro somewhere else?
    #define VULKAN_ALLOCATOR_TRACKING
#endif

enum HeapType
{
    HeapType_Device,
    HeapType_Staging,

    num_allocType
};

struct MemStats
{
    VkDeviceSize    m_used[num_allocType];
};

class Allocator
{
public:
    void Init(const VkPhysicalDevice vkPhysicalDevice, const VkDevice vkDevice);
    void Done();

    void GetMemStats(MemStats& memStats) const;
    VkDeviceMemory Alloc(const VkMemoryRequirements& memRequirements, HeapType allocType, const char* name);
    void Free(VkDeviceMemory vkMemory);

private:
    VkDevice m_vkDevice;

    // heap information and mapping of HeapType to Heap
    struct Heap
    {
        VkDeviceSize			        m_used;
        VkDeviceSize			        m_size;
        VkMemoryHeapFlags		        m_flags;
    };

    struct MemType
    {
        Heap*                           m_heap = nullptr;
        VkMemoryPropertyFlags           m_flags = 0;
        uint32_t                        m_vulkanMemTypeIndex;
        uint32_t                        m_vulkanMemTypeMask;
    };

    static const VkMemoryPropertyFlags  m_memoryTypeFlags[num_allocType];

    std::vector<Heap>                   m_heaps;
    MemType                             m_memType[num_allocType];

#ifdef VULKAN_ALLOCATOR_TRACKING
    // allocation tracking
    struct AllocData
    {
        static const size_t             NameSize = 128;
        char                            m_name[NameSize];
        Heap*                           m_heap;
        size_t                          m_size;
    };
    typedef std::map<VkDeviceMemory, AllocData> TMemoryToAlloc;
    TMemoryToAlloc                      m_memoryToHeap;
#endif
};