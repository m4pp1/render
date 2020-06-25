#include "stdafx.h"
#include "DeferredDestroy.h"
#include "LogicalDevice.h"

namespace DeferredDestroy
{
    LogicalDevice*      m_logicalDevice;
    VkPhysicalDevice    m_vkPhysicalDevice;

    std::vector<Data>   m_deferredDestroys;
    int                 m_frameIndex;

    void Init(LogicalDevice* logicalDevice, VkPhysicalDevice vkPhysicalDevice)
    {
        m_logicalDevice = logicalDevice;
        m_vkPhysicalDevice = vkPhysicalDevice;
        m_frameIndex = 0;
    }

    void Tick(size_t swapChainLength)
    {
        VkDevice vkLogicalDevice = m_logicalDevice->GetDevice();

        m_frameIndex++;
        for (std::vector<Data>::iterator iter = m_deferredDestroys.begin(); iter != m_deferredDestroys.end(); )
        {
            Data& data = *iter;
            if (m_frameIndex - data.frameIndex > swapChainLength)
            {
                switch (data.type)
                {
                #define VULKAN_DEFERRED_DESTROY(TYPE,FUNC) case Data::ResourceType_##TYPE: FUNC; break;
                #include "DeferredDestroyTypes.h"
                #undef VULKAN_DEFERRED_DESTROY
                case Data::ResourceType_DescriptorSet:
                    {
                        VkResult result = vkFreeDescriptorSets(vkLogicalDevice,
                            data.descriptorSetData.vkDescriptorPool,
                            data.descriptorSetData.numDescriptorSets,
                            data.descriptorSetData.vkDescriptorSets);
                        assert(result == VK_SUCCESS);
                    }
                    break;

                default: assert(false);
                }

                iter = m_deferredDestroys.erase(iter);
            }
            else
                ++iter;
        }
    }

    void Done()
    {
        m_frameIndex+=99;
        Tick(0);

        m_logicalDevice = nullptr;
        m_vkPhysicalDevice = nullptr;
    }
}