// we will have one PassChain, which can contain multiple scenes
// which simplifies inter-scene references

#include "stdafx.h"
#include "Renderer/Pass/Chain/SubPass.h"
#include "Renderer/Pass/Pass.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"

class PassChain : public Pass::ToggledCallbackClass, public DeviceAttachable
{
public:
    PassChain(const ResourceName& name);
    ~PassChain();
    
    void Setup_AddPass(Pass* pass) { assert(pass); m_passes.push_back(pass); }

    void Attach(Device* device);
    //Texture* GetTexture(const std::string& name) const; // hopefully placeholder
    void Detach(Device* device);

    void Begin(Device* device);
    void PostProcessAndEnd(Device* device);

protected:
    virtual void EnableToggled();

private:
    //void        Attach_CreateDepthStencil(Device* device);
    SubPass*    Attach_AddPass(Device* device, Pass* pass, SubPass* sourceSubPass);
    Attachment* Attach_FindAttachmentByName(const char* findAttachmentName, SubPass* sourceSubPass, SubPass* lastEnabledSubPass);
    SubPass*    Attach_AddSubPassSetup(const Pass::SubPassSetup& subPassSetup, SubPass* sourceSubPass, SubPass* lastEnabledSubPass, Pass* pass, const bool isNewEffect);

    size_t      Attach_FindAttachmentIndex(const Attachment* findAttachment) const;
    void        Attach_SetPresentFlags();
    void        Attach_SetDynamicSubPassInputs();
    void        Attach_SetNextLayoutsFromNeedLayouts();
    void        Attach_DebugDumpNeedNextOutputs();
    void        Attach_SetCanBindAsInputFlags();
    void        Attach_CreateRenderTargets(Device* device);
    void        Attach_AttachSubPasses(Device* device);

    void        BeginPass(Device* device, Pass* pass);
    void        EndPass(Device* device, Pass* pass);

    // setup
    #ifdef DEBUG_USE_OBJECT_NAMES
    std::string                     m_name;
    #endif
    std::vector<Pass*>              m_passes;
    bool                            m_attached;

    // attachment
    std::vector<Attachment*>        m_attachments;
    std::vector<Attachment>         m_tempAttachments;
    std::vector<SubPass*>           m_subPasses;
};
