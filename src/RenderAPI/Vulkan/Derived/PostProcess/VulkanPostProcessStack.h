#include "stdafx.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Derived/PostProcess/VulkanPostProcessStackItem.h"

class PostProcess;

class VulkanPostProcessStack
{
public:
    VulkanPostProcessStack();
    ~VulkanPostProcessStack();
    
    bool HasItems() const { return (m_builtPassDatas.size() != 0); }

    void Add(PostProcess* postProcess);

    void Attach(VulkanRenderPass* prevPass, const SwapChain& swapChain, const bool isMainPass);
    void Detach();

    void Render(Device* device, const size_t swapIndex);

private:
    BuiltPassData* Find(const char* name, size_t abortIndex);

    std::vector<PostProcess*>   m_postProcess;
    std::vector<BuiltPassData>  m_builtPassDatas;
    int                         m_nextPostProcessIndex;
};
