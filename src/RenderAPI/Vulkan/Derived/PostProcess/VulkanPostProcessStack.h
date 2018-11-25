// tbh, as this now encompasses the main pass, it isn't really (just) a PostProcessStack

#include "stdafx.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Derived/PostProcess/VulkanPostProcessStackItem.h"

class PostProcess;

class VulkanPostProcessStack
{
public:
    VulkanPostProcessStack();
    ~VulkanPostProcessStack();
    
    void Setup_AddPostProcess(PostProcess* postProcess) { m_postProcess.push_back(postProcess); }

    Pass* Attach(const SwapChain& swapChain, const bool isMainPass);
    void Detach();

    void Render(Device* device, const size_t swapIndex);

private:
    void        Attach_CreateDepthStencil(const SwapChain& swapChain);
    Pass*       Attach_AddPostProcess(PostProcess* postProcess, Pass* sourcePass);
    Attachment* Attach_FindAttachmentByName(const char* findAttachmentName, Pass* sourcePass);
    Pass*       Attach_AddPassSetup(const PostProcess::PassSetup& passSetup, Pass* sourcePass, const bool isNewEffect);

    size_t      Attach_FindAttachmentIndex(const Attachment* findAttachment) const;
    void        Attach_SetPresentFlags(const bool isMainPass);
    void        Attach_SetTransitionToWriteFlags();
    void        Attach_SetCanBindAsInputFlags();
    void        Attach_CreateRenderTargets();
    void        Attach_CreateRenderPasses();

    // setup
    std::vector<PostProcess*>   m_postProcess;

    // attachment
    std::vector<Attachment*>    m_attachments;
    std::vector<Pass*>          m_passes;
    Texture*                    m_depthStencil;
};
