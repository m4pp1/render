// we will have one PassChain, which can contain multiple scenes
// which simplifies inter-scene references

#include "stdafx.h"
#include "Renderer/PostProcess/Base/Pass.h"
#include "Renderer/PostProcess/Base/PostProcess.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"

class PostProcess;

class PassChain : public PostProcess::ToggledCallbackClass, public DeviceAttachable
{
public:
    PassChain(const ResourceName& name);
    ~PassChain();
    
    void Setup_AddPostProcess(PostProcess* postProcess) { m_postProcess.push_back(postProcess); }

    void Attach(Device* device);
    //Texture* GetTexture(const std::string& name) const; // hopefully placeholder
    void Detach(Device* device);

    void UpdateUniformBuffers(Device* device);

    void Begin(Device* device);
    void PostProcessAndEnd(Device* device);

protected:
    virtual void EnableToggled();

private:
    //void        Attach_CreateDepthStencil(Device* device);
    Pass*       Attach_AddPostProcess(Device* device, PostProcess* postProcess, Pass* sourcePass);
    Attachment* Attach_FindAttachmentByName(const char* findAttachmentName, Pass* sourcePass);
    Pass*       Attach_AddPassSetup(const PostProcess::PassSetup& passSetup, Pass* sourcePass, PostProcess* postProcess, const bool isNewEffect);

    size_t      Attach_FindAttachmentIndex(const Attachment* findAttachment) const;
    void        Attach_SetPresentFlags();
    void        Attach_SetTransitionToWriteFlags();
    void        Attach_SetCanBindAsInputFlags();
    void        Attach_CreateRenderTargets(Device* device);
    void        Attach_CreateRenderPasses(Device* device);

    void        Begin(Device* device, PostProcess* postProc);
    void        End(Device* device, PostProcess* postProc);

    // static data
    static std::vector<PassChain*>  s_allPassChains;

    // setup
    std::string                     m_name;
    std::vector<PostProcess*>       m_postProcess;
    bool                            m_attached;

    // attachment
    std::vector<Attachment*>        m_attachments;
    std::vector<Pass*>              m_passes;
};
