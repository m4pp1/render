#include "stdafx.h"
#include "RenderAPI/Base/Pass/Potato.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"
#include "RenderAPI/Vulkan/VulkanAttachable.h"
#include "RenderAPI/Vulkan/Abstractions/VulkanCommon.h"

class Device;
class PostProcess;
class VulkanRenderPass;
class VulkanPostProcessStack;

class VulkanPotato : public Potato, public VulkanAttachable
{
public:
    VulkanPotato(const ResourceName& name, const bool isMain);
    ~VulkanPotato();

    void AddPostProcess(PostProcess* postProcess); // to end

    void Begin();
    void PostProcessAndEnd();

protected:
    // VulkanAttachable interface
    virtual void Attached(LogicalDevice* logicalDevice, const SwapChain& swapChain);
    virtual void Detached(LogicalDevice* logicalDevice);

private:
    std::string m_name;
    VulkanRenderPass* m_renderPass;
    VulkanPostProcessStack* m_postProcessStack;
    bool m_isMain;
    bool m_attached;
};
