#include "stdafx.h"
#include "RenderAPI/Base/Pass/Potato.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"
#include "RenderAPI/Vulkan/VulkanAttachable.h"
#include "RenderAPI/Vulkan/Abstractions/VulkanCommon.h"

class Device;
class VulkanRenderPass;

// PostProcess is likely also an Attachable
// seemingly not, so possibly we want a global list of Potatos, not Attachables
class VulkanPostProcess
{
public:
    virtual ~VulkanPostProcess() {}

    virtual void Attach(const SwapChain& swapChain, const bool isFinal, VulkanRenderPass* input) = 0;
    virtual void Detach() = 0;
    virtual void Render(Device* device, const uint32_t swapIndex) = 0;

    VulkanRenderPass* m_renderPass; // currently: set in derived class, read by VulkanPotato
};

class VulkanPotato : public Potato, public VulkanAttachable
{
public:
    VulkanPotato(const ResourceName& name, const bool isMain);
    ~VulkanPotato();

    //static VkRenderPass GetMainVkRenderPass();
    void AddPostProcess(VulkanPostProcess* postProcess); // to end

    void Begin();
    void End(); // post process and end

protected:
    // VulkanAttachable interface
    virtual void Attached(LogicalDevice* logicalDevice, const SwapChain& swapChain);
    virtual void Detached(LogicalDevice* logicalDevice);

private:
    static VulkanPotato* s_mainPotato;
    VulkanRenderPass* m_renderPass;
    std::vector<VulkanPostProcess*> m_postProcess;
    bool m_attached;
};
