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
            ResourceType_DescriptorSet,
        } type;

        struct DescriptorSetParams // c doesn't like me referencing it if this is defined inside the anonymous union
        {
            static constexpr size_t MaxDescriptorSets = 8; // should be >= swap chain length, on my pixel-7 is '6' (though note 'FramesInFlight')

            VkDescriptorPool vkDescriptorPool;
            VkDescriptorSet vkDescriptorSets[MaxDescriptorSets];
            uint32_t numDescriptorSets;
        };

        union
        {
            #define VULKAN_DEFERRED_DESTROY(TYPE,FUNC) Vk##TYPE TYPE;
            #include "DeferredDestroyTypes.h"
            #undef  VULKAN_DEFERRED_DESTROY

            DescriptorSetParams descriptorSetData;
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

    inline void Destroy(VkDescriptorPool vkDescriptorPool, uint32_t descriptorSetCount, const VkDescriptorSet* pDescriptorSets)
    {
        Data destroyData;
        destroyData.type = Data::ResourceType_DescriptorSet;
        destroyData.frameIndex = m_frameIndex;

        Data::DescriptorSetParams& params = destroyData.descriptorSetData;
        params.vkDescriptorPool = vkDescriptorPool;
        assert(descriptorSetCount <= ARRAY_SIZE(params.vkDescriptorSets));
        memcpy(params.vkDescriptorSets, pDescriptorSets, descriptorSetCount * sizeof(VkDescriptorSet));
        params.numDescriptorSets = descriptorSetCount;

        DeferredDestroy::m_deferredDestroys.push_back(destroyData);
    }
}
