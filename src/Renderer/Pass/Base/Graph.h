// we will have one PassChain, which can contain multiple scenes
// which simplifies inter-scene references

#include "stdafx.h"
#include "Renderer/Pass/Base/GraphPass.h"
#include "Renderer/Pass/Base/GraphNode.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"

class Graph : public GraphNode::ToggledCallbackClass, public DeviceAttachable
{
public:
    Graph(const ResourceName& name);
    ~Graph();
    
    void Setup_AddPass(GraphNode* pass) { assert(pass); m_passes.push_back(pass); }

    void Attach(Device* device);
    //Texture* GetTexture(const std::string& name) const; // hopefully placeholder
    void Detach(Device* device);

    void Begin(Device* device);
    void PostProcessAndEnd(Device* device);

protected:
    virtual void EnableToggled();

private:
    //void        Attach_CreateDepthStencil(Device* device);
    GraphPass*  Attach_AddPass(Device* device, GraphNode* pass, GraphPass* sourceSubPass);
    Attachment* Attach_FindAttachmentByName(const char* findAttachmentName, GraphPass* sourceSubPass, GraphPass* lastEnabledSubPass);
    GraphPass*  Attach_AddSubPassSetup(const GraphNode::SubPassSetup& subPassSetup, GraphPass* sourceSubPass, GraphPass* lastEnabledSubPass, GraphNode* pass, const bool isNewEffect);

    size_t      Attach_FindAttachmentIndex(const Attachment* findAttachment) const;
    void        Attach_SetPresentFlags();
    void        Attach_SetDynamicSubPassInputs();
    void        Attach_SetNextLayoutsFromNeedLayouts();
    void        Attach_DebugDumpNeedNextOutputs();
    void        Attach_SetCanBindAsInputFlags();
    void        Attach_CreateRenderTargets(Device* device);
    void        Attach_AttachSubPasses(Device* device);

    void        BeginPass(Device* device, GraphNode* pass);
    void        EndPass(Device* device, GraphNode* pass);

    // setup
    #ifdef DEBUG_USE_OBJECT_NAMES
    std::string                     m_name;
    #endif
    std::vector<GraphNode*>         m_passes; // TODO: m_nodes[]
    bool                            m_attached;

    // attachment
    std::vector<Attachment*>        m_attachments;
    std::vector<Attachment>         m_tempAttachments;
    std::vector<GraphPass*>         m_subPasses; // TODO: m_passes[]
};
