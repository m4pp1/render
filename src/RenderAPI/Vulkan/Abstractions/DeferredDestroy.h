#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"

class LogicalDevice;

namespace DeferredDestroy
{
    void Init(LogicalDevice* logicalDevice, VkPhysicalDevice vkPhysicalDevice);
    void Tick(size_t swapChainLength);
    void Done();

    struct Data
    {
        enum ResourceType
        {
            #define VULKAN_DEFERRED_DESTROY(TYPE,FUNC) ResourceType_##TYPE,
            #include "DeferredDestroyTypes.h"
            #undef  VULKAN_DEFERRED_DESTROY
        } type;

        union
        {
            #define VULKAN_DEFERRED_DESTROY(TYPE,FUNC) Vk##TYPE TYPE;
            #include "DeferredDestroyTypes.h"
            #undef  VULKAN_DEFERRED_DESTROY
        };

        int frameIndex;
    };
  
    extern std::vector<Data> m_deferredDestroys;
    extern int m_frameIndex;

    // changed data.##TYPE to data.TYPE
    // https://stackoverflow.com/questions/46356185/pasting-formed-an-invalid-processing-token
    #define VULKAN_DEFERRED_DESTROY(TYPE,FUNC) \
        inline void Destroy(Vk##TYPE object) \
        { \
            Data data; \
            data.type = Data::ResourceType_##TYPE; \
            data.TYPE = object; \
            assert(object); \
            data.frameIndex = m_frameIndex; \
            m_deferredDestroys.push_back(data); \
        }
    #include "DeferredDestroyTypes.h"
    #undef  VULKAN_DEFERRED_DESTROY
}
