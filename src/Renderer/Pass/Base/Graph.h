// we will have one Graph, which can contain multiple scenes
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
    
    void Setup_AddNode(GraphNode* node) { assert(node); m_nodes.push_back(node); }

    void Attach(Device* device);
    //Texture* GetTexture(const std::string& name) const; // hopefully placeholder
    void Detach(Device* device);

    void Begin(Device* device);
    void PostProcessAndEnd(Device* device);

protected:
    virtual void EnableToggled();

private:
    //void        Attach_CreateDepthStencil(Device* device);
    GraphPass*  Attach_AddNode(Device* device, GraphNode* node, GraphPass* sourceSubPass);
    Attachment* Attach_FindAttachmentByName(const char* findAttachmentName, GraphPass* sourceSubPass, GraphPass* lastEnabledSubPass);
    GraphPass*  Attach_AddSubPassSetup(const GraphNode::SubPassSetup& subPassSetup, GraphPass* sourceSubPass, GraphPass* lastEnabledSubPass, GraphNode* node, const bool isNewEffect);

    size_t      Attach_FindAttachmentIndex(const Attachment* findAttachment) const;
    void        Attach_SetPresentFlags();
    void        Attach_SetDynamicSubPassInputs();
    void        Attach_SetNextLayoutsFromNeedLayouts();
    void        Attach_DebugDumpNeedNextOutputs();
    void        Attach_SetCanBindAsInputFlags();
    void        Attach_CreateRenderTargets(Device* device);
    void        Attach_AttachSubPasses(Device* device);

    void        BeginNode(Device* device, GraphNode* node);
    void        EndNode(Device* device, GraphNode* node);

    // setup
    #ifdef DEBUG_USE_OBJECT_NAMES
    std::string                     m_name;
    #endif
    std::vector<GraphNode*>         m_nodes;
    bool                            m_attached;

    // attachment
    std::vector<Attachment*>        m_attachments;
    std::vector<Attachment>         m_tempAttachments;
    std::vector<GraphPass*>         m_passes;
};
