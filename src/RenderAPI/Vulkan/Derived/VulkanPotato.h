#include "stdafx.h"
#include "RenderAPI/Base/Pass/Potato.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"
#include "RenderAPI/Vulkan/VulkanAttachable.h"
#include "RenderAPI/Vulkan/Abstractions/VulkanCommon.h"

class Device;
class VulkanRenderPass;

// PostProcess is likely also an Attachable

class VulkanPotato : public Potato, public VulkanAttachable
{
public:
    VulkanPotato(const ResourceName& name, const bool isMain);
    ~VulkanPotato();

    static VkRenderPass GetMainVkRenderPass();

    void Begin();
    void End();

protected:
    // VulkanAttachable interface
    virtual void Attached(LogicalDevice* logicalDevice, const SwapChain& swapChain);
    virtual void Detached(LogicalDevice* logicalDevice);

private:
    static VulkanPotato* s_mainPotato;
    VulkanRenderPass* m_renderPass;
};
