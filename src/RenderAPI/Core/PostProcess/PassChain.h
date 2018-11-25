// tbh, as this now encompasses the main pass, it isn't really (just) a PostProcessStack

#include "stdafx.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Core/PostProcess/Pass.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"

class PostProcess;

class PassChain
{
public:
    PassChain(const ResourceName& name, const bool isMain);
    ~PassChain();
    
    void Setup_AddPostProcess(PostProcess* postProcess) { m_postProcess.push_back(postProcess); }

    static void StaticAttach();
    static void StaticDetach();

    void Attach();
    void Detach();

    void Begin(Device* device);
    void PostProcessAndEnd(Device* device);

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

    // static data
    static std::vector<PassChain*>  s_allPassChains;

    // setup
    std::string                     m_name;
    std::vector<PostProcess*>       m_postProcess;
    bool                            m_isMain;
    bool                            m_attached;

    // attachment
    std::vector<Attachment*>        m_attachments;
    std::vector<Pass*>              m_passes;
    Texture*                        m_depthStencil;
};
