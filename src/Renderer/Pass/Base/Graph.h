// we will have one Graph, which can contain multiple scenes
// which simplifies inter-scene references

#include "stdafx.h"
#include "Renderer/Pass/Base/GraphBuilderLegacy.h" // i don't want this here, but it's an improvement on: #include "Renderer/Pass/Base/GraphPass.h"
#include "Renderer/Pass/Base/GraphNode.h" // ideally this wouldn't be here either, but we derive GraphNode::ToggledCallbackClass
#include "RenderAPI/Core/DebugUtil/ResourceName.h"

struct Attachment;

class Graph : public GraphNode::ToggledCallbackClass, public DeviceAttachable
{
public:
    Graph(const ResourceName& name, const bool halfResGBufferHack);
    ~Graph();
    
    void Setup_AddNode(GraphNode* node) { assert(node); m_nodes.push_back(node); }

    void Attach(Device* device);
    void Detach(Device* device);

    void Begin(Device* device);
    void PostProcessAndEnd(Device* device);

protected:
    // methods only required by GraphBuilder
    friend class GraphBuilder2::Builder;
    Attachment* Attach_CreateAndAddAttachment(const char* outputName, DeviceRenderTargetFormat format, uint width, uint height, uint depth, uint numMips, uint numLayers, GraphBuilder::OutputType outputType);
    Attachment* Attach_FindAttachmentByName(const char* findAttachmentName, GraphPass* sourcePass, GraphPass* lastEnabledPass);
    GraphPass*  Attach_AddPassSetup(const GraphBuilder::PassSetup& passSetup, GraphPass* sourcePass, GraphPass* lastEnabledPass, GraphNode* node, const bool isNewEffect);
    void        Attach_PostAddUpdateBuilderParams(const GraphBuilder::PassSetup& passSetup, GraphPass* newPass, GraphBuilder2::BuilderParams& builderParams);

    // virtuals from ToggledCallbackClass
    virtual void EnableToggled() override;

private:
    //void        Attach_CreateDepthStencil(Device* device);
    GraphPass*  Attach_AddNode(Device* device, GraphNode* node, GraphPass* sourcePass, GraphBuilder2::Builder& builder, GraphBuilder2::BuilderParams& builderParams);

    size_t      Attach_FindAttachmentIndex(const Attachment* findAttachment) const;
    void        Attach_SetPresentFlags();
    void        Attach_SetDynamicPassInputs();
    void        Attach_SetNextLayoutsFromNeedLayouts();
    void        Attach_DebugDumpNeedNextOutputs();
    void        Attach_SetCanBindAsInputFlags();
    void        Attach_CreateRenderTargets(Device* device);
    void        Attach_AttachPasses(Device* device);

    void        BeginNode(Device* device, GraphNode* node);
    void        EndNode(Device* device, GraphNode* node);

    // setup
    #ifdef DEBUG_USE_OBJECT_NAMES
    std::string                     m_name;
    #endif
    std::vector<GraphNode*>         m_nodes;
    bool                            m_attached;
    bool                            m_halfResGBufferHack;

    // attachment
    std::vector<Attachment*>        m_attachments;
    std::vector<Attachment>         m_tempAttachments;
    std::vector<GraphPass*>         m_passes;
};
