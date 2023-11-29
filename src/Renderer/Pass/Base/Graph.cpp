#include "stdafx.h"
#include "Renderer/Pass/Base/Graph.h"
#include "Renderer/Pass/Base/GraphPass.h"
#include "Renderer/Pass/Base/GraphBuilderLegacy.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Device.h"
#include "System/Log.h"
#include "System/Timer.h"

//#define DEBUG_DUMP_NEED_NEXT_OUTPUTS
//#define PROFILE_LOG_RECALC_TIME

const size_t MaxTempAttachments = 8; // arbitrary number, just need a fixed size array

// graphviz is https://graphviz.org/
// or just paste results to: https://sketchviz.com/new
class GraphViz
{
public:
    void Start()
    {
        Log("digraph G {\n");
        Log("\tgraph [style = filled; color = lightgrey]\n");
        Log("\tnode [style = filled; color = lightblue]\n");
        Log("\tedge [color = purple]\n");
        Log("\t\n");
    }

    void Open(GraphNode* pass)
    {
        const std::string name = pass->GetName();

        Log("\tsubgraph cluster_%s {\n", GraphVizify(name).c_str());
        Log("\t\tlabel=\"*%s*\";\n", GraphVizify(name).c_str());

        m_lastName = name;
    }

    void AddInput(
        const GraphPass* prevPass, const GraphPass* currPass,
        const Attachment* attachment, const int m, const int a,
        const TextureLayout oldLayout, const TextureLayout newLayout)
    {
        m_anyAdded = true;

        std::string subresourceName = attachment->m_name;
        if (attachment->m_numMips > 1)
            subresourceName += std::string("_mip") + std::to_string(m);
        if (attachment->m_numLayers > 1)
            subresourceName += std::string("_layer") + std::to_string(a);

        std::string oldColor = TextureLayoutToColor(oldLayout);
        std::string newColor = TextureLayoutToColor(newLayout);

        Log("\t\t%s -> %s [label=\"%s\" color=\"%s;0.5:%s\"];\n",
            GraphVizify(prevPass->m_name).c_str(),
            GraphVizify(currPass->m_name).c_str(),
            GraphVizify(subresourceName).c_str(),
            oldColor.c_str(),
            newColor.c_str(),
            m, a);
    }

    void Close()
    {
        if (m_anyAdded == false)
            Log("\t\t%s;\n", GraphVizify(m_lastName).c_str());

        Log("\t};\n");
    }

    void Stop()
    {
        Log("}\n");
    }

private:
    std::string GraphVizify(const std::string& input)
    {
        std::string output = input;
        for (char* c = const_cast<char*>(output.c_str()); *c; c++)
            if (*c == ' ' || *c == '-')
                *c = '_';
        return output;
    }

    std::string TextureLayoutToColor(const TextureLayout layout)
    {
        switch (layout)
        {
        case num_TextureLayout:         return "black";
        case TextureLayout_Read:        return "green";
        case TextureLayout_Write:       return "red";
        case TextureLayout_ReadWrite:   return "blue";
        }
        assert(false);
        return "orange";
    }

    bool m_anyAdded = false;
    std::string m_lastName;
};

Graph::Graph(const ResourceName& name, const bool halfResGBufferHack)
    : m_attached(false)
    , m_halfResGBufferHack(halfResGBufferHack)
{
#ifdef DEBUG_USE_OBJECT_NAMES
    m_name = name.m_text;
#endif
}

Graph::~Graph()
{
    for (GraphNode* node : m_nodes)
        delete node;
}

void Graph::Attach(Device* device)
{
    //Attach_CreateDepthStencil(device);

    // this gets the scaled resolution, ultimately we may need something like Pass::GetNeedsNativeResolution() to force this
    GraphNode::TemplateData templateData;
    templateData.m_width = device->GetWidth();
    templateData.m_height = device->GetHeight();

    GraphBuilder2::BuilderParams builderParams;
    builderParams.m_templateData = templateData;
    builderParams.m_sourcePass = nullptr;
    builderParams.m_lastEnabledPass = nullptr;
    GraphBuilder2::Builder builder(this, builderParams);
    builderParams.m_builder = &builder;

    // previous design was 'create on demand', ie. Graph::Attach_AddPassSetup() calls Attach_FindAttachmentByName() then if it fails calls Attach_CreateAndAddAttachment().
    // i'd like the new design to be explicit, so let's create things which genuinely should exist first
    {
        uint w = templateData.m_width;
        uint h = templateData.m_height;

        // >> another 'create on demand' case. the depth buffer would have been created with the deferred pass, so it would have inherited its scale.
        //    this only arises when DEVICE_USE_DOWNSCALE isn't defined, and [see RenderApplication::UseGBufferOnlyHalfRes()]
        if (m_halfResGBufferHack)
            w /= 2, h /= 2;
        // <<

        // create global depth buffer
        Attach_CreateAndAddAttachment(
            GraphBuilder::PassSetup::AttachmentNameDepth, 
            num_DeviceRenderTargetFormat, 
            w, h, 1, 
            1, 1, 
            GraphBuilder::OutputType::Depth);
        builderParams.m_hDepth = builder.FindResourceByName(GraphBuilder::PassSetup::AttachmentNameDepth);
    }

    GraphPass* sourcePass = nullptr;
    for (GraphNode* node : m_nodes)
    {
        node->Attach(device);

        // history lesson: 
        // - before it was possible to dynamically enable/disable GraphNodes
        //   i hooked GraphNode::TweakEventRaised() to trigger a full re-attach (detach/attach cycle)
        //   as i only intended tweak events to enable/disable passes
        // - it's now possible this to change dynamically (eg. it's an even frame number, we need to run different taa logic)
        // - consequently back then it was valid to call GraphPass::IsEnabled() here, which would set AttachmentNameLastEnabled
        // - but at attach time, we no longer know if a pass is enabled at attach time, 
        //   this logic (and AttachmentNameLastEnabled) are fairly meaningless
        // - i've managed to remove more of this gunk now, but this bit still remains
        // 
        //if (node->IsEnabled()) // TODO: #StaticPassRelic << 'lastEnabledPass' is therefore technically wrong
            sourcePass = Attach_AddNode(device, node, sourcePass, builder, builderParams);
    }

    Attach_SetPresentFlags();
    Attach_CreateRenderTargets(device);
    Attach_SetCanBindAsInputFlags();
    Attach_AttachPasses(device);

    m_attached = true;
}

//void Graph::Attach_CreateDepthStencil(Device* device)
//{
//    m_depthStencil = device->CreateDepthBuffer(ResourceName("DepthStencil"), device->GetWidth(), device->GetHeight());
//}

GraphPass* Graph::Attach_AddNode(Device* device, GraphNode* node, GraphPass* sourcePass, GraphBuilder2::Builder& builder, GraphBuilder2::BuilderParams& builderParams)
{
    assert(!m_attached);

    builderParams.m_callerNode = node;
    builderParams.m_isNewNode = true;
    builderParams.m_numResultsAdded = 0;
    builderParams.m_resultPass = nullptr;
    builderParams.m_sourcePass = sourcePass;
    builderParams.m_lastEnabledPass = sourcePass;

    // frustratingly, we still have to call this per node as it's reliant on state
    // i think this is fixable, but possibly only after the Builder::AddPass() issue mentioned in FindResourceByName()
    builderParams.m_hSource = sourcePass ? builder.FindResourceByName(GraphBuilder::PassSetup::AttachmentNameSource) : GraphBuilder2::ResourceHandle::Invalid;

    std::vector<GraphBuilder::PassSetup> passSetups;
    node->Build(builder, builderParams);
    assertm(builderParams.m_numResultsAdded == 1, "PostProcess did not have exactly one PassSetup with m_isResult set");

    builderParams.m_sourcePass = builderParams.m_resultPass;
    return builderParams.m_resultPass; // return value is becoming fairly redundant, shuold use 'builderParams.m_sourcePass' instead
}

void Graph::Attach_PostAddUpdateBuilderParams(const GraphBuilder::PassSetup& passSetup, GraphPass* newPass, GraphBuilder2::BuilderParams& builderParams)
{
    if (passSetup.m_isResult)
    {
        builderParams.m_numResultsAdded++;//numResult++;

        // outputs without a colour output shouldn't update this, or passes after ShadowCasterSceneGraphNode with !WriteColourBuffer
        // call Graph::Attach_FindAttachmentByName() and fail on an assert, because it didn't write one
        if (passSetup.HasColourOutput())
            builderParams.m_resultPass = newPass;//outputPass = newPass;
    }

    builderParams.m_lastEnabledPass = newPass;
    builderParams.m_isNewNode = false;
}

GraphPass* Graph::Attach_AddPassSetup(const GraphBuilder::PassSetup& passSetup, GraphPass* sourcePass, GraphPass* lastEnabledPass, GraphNode* node, const bool isNewEffect)
{
    GraphPass* pass = new GraphPass(passSetup);

    if (passSetup.m_name == "mainScene-applyLight" ||
        passSetup.m_name == "ssao-calc")
        pass = pass;

    if (isNewEffect)
        pass->m_flags |= GraphPass::Flag_IsNewEffect;

    pass->m_ownerNode = node;
    if (passSetup.m_renderCallbackID != -1)
    {
        pass->m_flags |= GraphPass::Flag_IsCallbackPass;
        pass->m_callbackID = passSetup.m_renderCallbackID;
    }

    pass->m_externalEnabledFlagPtr = passSetup.m_enabledFlagPtr;

    const glm::vec4 defaultClearColour(Device::s_clearColour);
    bool firstResult = true;
    for (const GraphBuilder::PassSetup::OutputRef& outputRef : passSetup.m_outputs)
    {
        assert(outputRef.m_names.size() == 1);
        const char* outputName = outputRef.m_names[0].c_str();

        Attachment* attachment = Attach_FindAttachmentByName(outputName, sourcePass, lastEnabledPass);
        if (!attachment)
        {
            attachment = Attach_CreateAndAddAttachment(
                outputName,
                outputRef.m_format,
                passSetup.m_width,
                passSetup.m_height,
                passSetup.m_depth,
                outputRef.m_numMips,
                outputRef.m_numLayers,
                outputRef.m_type);
        }

        AttachmentRef* attachmentRef = &pass->m_attachmentRefs[pass->m_numAttachmentRefs++];

        attachmentRef->m_attachment = attachment;
        attachmentRef->m_viewData = outputRef.m_viewData;
        attachmentRef->m_blendMode = outputRef.m_blendMode;
        attachmentRef->m_needLayout = TextureLayout_Write;
        attachmentRef->m_loadOp = outputRef.m_loadOp;
        attachmentRef->m_clearColour = outputRef.m_useCustomClear ? outputRef.m_customClearColour : defaultClearColour;

        if (outputRef.m_blendMode != BlendMode_None)
            assertm(attachmentRef->m_loadOp == LoadOp::Load, "pass %s output %s specifies a blend mode, but LoadOp isn\'t load", passSetup.m_name.c_str(), outputName);

        if (outputRef.m_skipDescriptorWrite)
            attachmentRef->m_flags |= AttachmentRef::Flag_SkipDescriptorWrite;

        // TODO: this isn't going to work for USE_BUILDER created passes, as the name has already been resolved
        if (!strcmp(outputName, GraphBuilder::PassSetup::AttachmentNameSource))
            attachmentRef->m_flags |= AttachmentRef::Flag_ReadsAttachmentSource;

        if (!strcmp(outputName, GraphBuilder::PassSetup::AttachmentNameLastEnabled))
            attachmentRef->m_flags |= AttachmentRef::Flag_ReadsLastEnabledPass;

        if (passSetup.m_isResult && firstResult)
        {
            attachmentRef->m_flags |= AttachmentRef::Flag_IsResult;
            pass->m_flags |= GraphPass::Flag_IsResult;
            firstResult = false;
        }

        pass->m_outputs.push_back(attachmentRef);

#if 0//def VULKAN << this was breaking deferred lighting
        pass->m_flags |= GraphPass::Flag_UseRenderPass; // TODO: fixme, hack until i fix transition problems
#else
        if (attachment->m_type != GraphBuilder::OutputType::CPU)
            pass->m_flags |= GraphPass::Flag_UseRenderPass;
#endif
    }

    for (size_t shaderType = 0; shaderType < num_ShaderType; ++shaderType)
    {
        for (const GraphBuilder::PassSetup::InputRef& inputRef : passSetup.m_inputs[shaderType])
        {
            switch (inputRef.m_type)
            {
                case GraphBuilder::PassSetup::InputRef::PassInput:
                {
                    assert(inputRef.m_names.size() == 1);
                    const char* inputName = inputRef.m_names[0].c_str();

                    assert(shaderType == ShaderType_Frag);

                    Attachment* attachment = Attach_FindAttachmentByName(inputName, sourcePass, lastEnabledPass);
                    assertm(attachment, "%s: could not find attachment %s", passSetup.m_name.c_str(), inputName);

                    // search to see if this has been referenced as an output
                    // (this is really only intended to ensure depthstencils share an AttachmentRef)
                    AttachmentRef* attachmentRef = nullptr;
                    for (int i = 0; i < pass->m_numAttachmentRefs; ++i)
                    {
                        AttachmentRef* prevAttachmentRef = &pass->m_attachmentRefs[i];

                        if (prevAttachmentRef->m_attachment == attachment && prevAttachmentRef->m_needLayout == TextureLayout::TextureLayout_Write)
                        {
                            const uint32_t attachmentNumMips = prevAttachmentRef->m_attachment->m_numMips;
                            const uint32_t attachmentNumLayers = prevAttachmentRef->m_attachment->m_numLayers;

                            uint32_t prevBaseMip, prevNumMips, prevBaseLayer, prevNumLayers;
                            prevAttachmentRef->m_viewData.ParseToRange(
                                attachmentNumMips, attachmentNumLayers,
                                prevBaseMip, prevNumMips, prevBaseLayer, prevNumLayers);

                            uint32_t currBaseMip, currNumMips, currBaseLayer, currNumLayers;
                            inputRef.m_viewData.ParseToRange(
                                attachmentNumMips, attachmentNumLayers,
                                currBaseMip, currNumMips, currBaseLayer, currNumLayers);

                            if (currBaseMip   >= prevBaseMip   && currBaseMip   < prevBaseMip   + prevNumMips &&
                                currBaseLayer >= prevBaseLayer && currBaseLayer < prevBaseLayer + prevNumLayers)
                            {
                                attachmentRef = prevAttachmentRef;
                                assertm(attachment->IsDepth(), "subresource read/write overlap only expected for depth/stencil textures");
                            }
                        }
                    }

                    if (attachmentRef)
                    {
                        // reuse original output's attachmentRef
                        attachmentRef->m_needLayout = TextureLayout_ReadWrite;
                    }
                    else
                    {
                        // create new attachmentRef
                        attachmentRef = &pass->m_attachmentRefs[pass->m_numAttachmentRefs++];

                        attachmentRef->m_attachment = attachment;
                        attachmentRef->m_needLayout = TextureLayout_Read;
                    }

                    attachmentRef->m_viewData = inputRef.m_viewData;

                    // we need to set these regardless
                    // if we're reusing an output, it's fine as it won't use these members
                    attachmentRef->m_samplerName = inputRef.m_samplerName;
                    attachmentRef->m_samplerSetup = inputRef.m_samplerSetup;

                    if (inputRef.m_skipDescriptorWrite)
                        attachmentRef->m_flags |= AttachmentRef::Flag_SkipDescriptorWrite;

                    if (inputRef.m_aspect == GraphBuilder::PassSetup::InputRef::Stencil)
                        attachmentRef->m_flags |= AttachmentRef::Flag_ReadStencil;

                    if (!strcmp(inputName, GraphBuilder::PassSetup::AttachmentNameSource))
                        attachmentRef->m_flags |= AttachmentRef::Flag_ReadsAttachmentSource;

                    pass->m_passInputs.push_back(attachmentRef);
                }
                break;

                case GraphBuilder::PassSetup::InputRef::File:
                {
                    FileInput fileInput;

                    fileInput.m_samplerName = inputRef.m_samplerName;
                    fileInput.m_filenames = inputRef.m_names;
                    fileInput.m_forceLinear = inputRef.m_forceLinear;
                    fileInput.m_samplerSetup = inputRef.m_samplerSetup;

                    pass->m_fileInputs[shaderType].push_back(fileInput);
                }
                break;
            }
        }
    }

    for (const MaterialSetup::CustomSamplerSetup& samplerSetup : passSetup.m_customSamplerSetups)
        pass->m_customSamplerSetups.push_back(samplerSetup);

    m_passes.push_back(pass);
    return pass;
}

Attachment* Graph::Attach_CreateAndAddAttachment(const char* outputName, DeviceRenderTargetFormat format, uint width, uint height, uint depth, uint numMips, uint numLayers, GraphBuilder::OutputType outputType)
{
    Attachment* attachment = new Attachment(outputName); // TODO: should pass below to ctor
   
    attachment->m_renderTargetFormat = format;
    attachment->m_width = width;
    attachment->m_height = height;
    attachment->m_depth = depth;
    attachment->m_numMips = numMips;
    attachment->m_numLayers = numLayers;
    attachment->m_type = outputType;

    m_attachments.push_back(attachment);

    return attachment;
}

Attachment* Graph::Attach_FindAttachmentByName(const char* findAttachmentName, GraphPass* sourcePass, GraphPass* lastEnabledPass)
{
    // check for trivial searches
    GraphPass* passToSearch = nullptr;
    if (!strcmp(findAttachmentName, GraphBuilder::PassSetup::AttachmentNameSource))
        passToSearch = sourcePass;
    else if (!strcmp(findAttachmentName, GraphBuilder::PassSetup::AttachmentNameLastEnabled))
        passToSearch = lastEnabledPass;

    if (passToSearch != nullptr)
    {
        // chose the first non-depth output from the pass
        for (AttachmentRef* attachmentRef : passToSearch->m_outputs)
            if (attachmentRef->m_attachment->IsDepth() == false)
                return attachmentRef->m_attachment;

        return nullptr;
    }

    // full scan
    for (GraphPass* pass : m_passes)
        for (AttachmentRef* attachmentRef : pass->m_outputs)
            if (attachmentRef->m_attachment->m_name == findAttachmentName)
                return attachmentRef->m_attachment;

    // USE_BUILDER: search the created attachments (surely this is way less weird than searching the passes anyway?! TODO: fixme?)
    for (Attachment* attachment : m_attachments)
        if (attachment->m_name == findAttachmentName)
            return attachment;

    return nullptr;
}

size_t Graph::Attach_FindAttachmentIndex(const Attachment* findAttachment) const
{
    size_t index = 0;
    for (const Attachment* attachment : m_attachments)
    {
        if (attachment == findAttachment)
            return index;

        index++;
    }
    
    assert(false);
    return -1;
}

void Graph::Attach_SetPresentFlags()
{
    GraphPass* lastPass = nullptr;
    for (GraphPass* pass : m_passes)
        if (pass->m_flags & GraphPass::Flag_IsResult)
            lastPass = pass;

    assert(lastPass);
    //lastPass->m_flags |= GraphPass::Flag_IsPresent;

    for (AttachmentRef* attachmentRef : lastPass->m_outputs)
        if (attachmentRef->m_attachment->IsDepth())
            ;
        else
            attachmentRef->m_attachment->m_type = GraphBuilder::OutputType::Present;
}

// note: m_enabled flags are valid by the point this function is called
void Graph::Attach_SetDynamicPassInputs()
{
    // update attachment references
    Attachment* lastResultAttachment = nullptr;
    Attachment* lastPassOutputAttachment = nullptr;
    GraphNode* lastNode = nullptr;
    for (GraphPass* pass : m_passes)
    {
        // skip anything disabled
        if (pass->m_isEnabled == false)
            continue;

        if (pass->m_ownerNode != lastNode)
        {
            lastPassOutputAttachment = nullptr;
            lastNode = pass->m_ownerNode;
        }

        for (AttachmentRef& ref : pass->m_attachmentRefs)
        {
            if (ref.m_flags & AttachmentRef::Flag_ReadsAttachmentSource)
            {
                assert(lastResultAttachment);
                ref.m_attachment = lastResultAttachment;
            }

            if (ref.m_flags & AttachmentRef::Flag_ReadsLastEnabledPass)
            {
                assert(lastPassOutputAttachment);
                ref.m_attachment = lastPassOutputAttachment;
            }
        }

        // next two pieces of logic have some fairly crummy assumptions that the first output isn't depth
        if (pass->m_flags & GraphPass::Flag_IsResult)
            lastResultAttachment = pass->m_outputs[0]->m_attachment;

        if (pass->m_isEnabled)
            lastPassOutputAttachment = pass->m_outputs[0]->m_attachment;
    }
}

int FindAttachmentInArray(const std::vector<Attachment*>& attachments, const Attachment* attachment)
{
    for (int ai = 0; ai < attachments.size(); ++ai)
    {
        if (attachments[ai] == attachment)
        {
            return ai;
        }
    }

    return -1;
}

const GraphPass* FindPassContainingAttachmentRef(const std::vector<GraphPass*>& passes, const AttachmentRef* attachmentRef)
{
    for (const GraphPass* pass : passes)
        for (int ari = 0; ari < pass->m_numAttachmentRefsIncludingTemps; ++ari)
            if (&pass->m_attachmentRefs[ari] == attachmentRef)
                return pass;
    
    return nullptr;
}

void Graph::Attach_SetNextLayoutsFromNeedLayouts()
{
    static bool dumpGraphViz = true;
    GraphViz gv;

    if (dumpGraphViz)
        gv.Start();

    // reset AttachmentRef state
    for (GraphPass* pass : m_passes)
    {
        for (AttachmentRef& ref : pass->m_attachmentRefs)
        {
            ref.m_flags &= ~AttachmentRef::Flag_IsFirstReference;
            ref.m_needLayout = ref.m_nextLayout = num_TextureLayout;
        }
    }

    // now traverse the attachments, setting m_needLayout as we go
    // each time we reference something, fix up the last reference to it's m_nextLayout
    struct AttachmentState
    {
        AttachmentState()
        {
            memset(m_lastRef, 0, sizeof(m_lastRef));
        }

        AttachmentRef*  m_lastRef[TextureViewData::MaxMips][TextureViewData::MaxLayers];
    };
    std::vector<AttachmentState> attachmentStates;
    attachmentStates.resize(m_attachments.size() + m_tempAttachments.size()); // TODO: this can just be a vector<AttachmentRef> (with clearing)

    GraphPass* lastPass = nullptr;
    for (GraphPass* pass : m_passes)
    {
        GraphNode* currOwner = pass->m_ownerNode;
        GraphNode* lastOwner = lastPass ? lastPass->m_ownerNode : nullptr;

        if (dumpGraphViz && currOwner != lastOwner)
        {
            if (lastOwner)
                gv.Close();

            gv.Open(currOwner);
        }

        // skip anything disabled
        if (pass->m_isEnabled)
        {
            if (pass->m_name == "debug")
                printf("plap\n");

            // calculate m_needLayout
            for (AttachmentRef* ref : pass->m_outputs)
            {
                ref->m_needLayout = TextureLayout_Write;
            }

            for (AttachmentRef* ref : pass->m_passInputs)
            {
                if (ref->m_needLayout == TextureLayout_Write)
                {
                    assertm(ref->m_attachment->IsDepth(), "ReadWrite operations only supported on depthstencil textures");
                    ref->m_needLayout = TextureLayout_ReadWrite;
                }
                else
                {
                    assert(ref->m_needLayout == num_TextureLayout);
                    ref->m_needLayout = TextureLayout_Read;
                }
            }

            // for subresources we accessed, set their previous usage's m_nextLayout
            for (size_t i = 0; i < pass->m_numAttachmentRefsIncludingTemps; ++i)
            {
                AttachmentRef* ref = &pass->m_attachmentRefs[i];

                // find out which attachment index it is
                Attachment* attachment = ref->m_attachment;
                int attachmentIndex = -1;
                if ((ref->m_flags & AttachmentRef::Flag_IsTempAttachment) == 0)
                {
                    attachmentIndex = FindAttachmentInArray(m_attachments, attachment);
                }
                else
                {
                    for (int ai = 0; ai < m_tempAttachments.size(); ++ai)
                    {
                        if (&m_tempAttachments[ai] == attachment)
                        {
                            attachmentIndex = ai + (int)m_attachments.size();
                        }
                    }
                }
                assert(attachmentIndex != -1);
                AttachmentState* attachmentState = &attachmentStates[attachmentIndex];

                // gather the subresource range
                uint32_t baseMip, numMips, baseLayer, numLayers;
                ref->m_viewData.ParseToRange(attachment->m_numMips, attachment->m_numLayers, baseMip, numMips, baseLayer, numLayers);

                // iterate over subresources
                int savedIsFirstReference = -1;
                for (uint32_t m = baseMip; m < baseMip + numMips; ++m)
                {
                    for (uint32_t a = baseLayer; a < baseLayer + numLayers; ++a)
                    {
                        // find the previous reference to this subresource
                        AttachmentRef* lastAttachmentToAccessSubresource = attachmentState->m_lastRef[m][a];
                        int isFirstReference = (lastAttachmentToAccessSubresource == nullptr) ? 1 : 0;

                        if (!isFirstReference)
                        {
                            // update it's nextLayout, if possible
                            TextureLayout oldNextLayout = lastAttachmentToAccessSubresource->m_nextLayout;
                            if (oldNextLayout == num_TextureLayout)
                                lastAttachmentToAccessSubresource->m_nextLayout = ref->m_needLayout; // not referenced before
                            else if (oldNextLayout == ref->m_needLayout)
                                ; // previous nextLayout was same as ours, no point updating
                            else
                                assertm(false, "attachment's nextLayout could not be trivially updated");

                            if (dumpGraphViz)
                            {
                                const GraphPass* sourcePass = FindPassContainingAttachmentRef(m_passes, lastAttachmentToAccessSubresource);
                                gv.AddInput(
                                    sourcePass, pass,
                                    attachment, m, a,
                                    lastAttachmentToAccessSubresource->m_needLayout, ref->m_needLayout);
                            }
                        }

                        // when appropriate, set Flag_IsFirstReference (so we know to be be LAYOUT_UNDEFINED)
                        if (savedIsFirstReference == -1)
                            savedIsFirstReference = (int)isFirstReference;
                        else
                            assertm(savedIsFirstReference == isFirstReference, "isFirstReference is inconsistent for range of subresources");

                        if (isFirstReference)
                            ref->m_flags |= AttachmentRef::Flag_IsFirstReference;

                        // finally, update the m_lastRef
                        assert(m < TextureViewData::MaxMips&& a < TextureViewData::MaxLayers);
                        attachmentState->m_lastRef[m][a] = ref;
                    }
                }
            }
        }

        lastPass = pass;
    }

    if (dumpGraphViz && lastPass)
        gv.Close();

    // set sensible defaults for anything we didn't re-reference
    for (GraphPass* pass : m_passes)
    {
        for (size_t i = 0; i < pass->m_numAttachmentRefsIncludingTemps; ++i)
        {
            AttachmentRef* ref = &pass->m_attachmentRefs[i];

            if (ref->m_nextLayout == num_TextureLayout)
            {
                #ifdef VK_ALL_TEXTURES_START_UNDEFINED
                // copy m_needLayout to m_nextLayout
                ref->m_nextLayout = attachmentState.m_attachmentRef->m_needLayout;
                #else
                // leave everything in consistent state (primarily for VK_STRICT_INITIAL_LAYOUT)
                TextureLayout nextLayout = TextureLayout_Write;
                if (ref->m_flags & AttachmentRef::Flag_IsTempAttachment)
                {
                    // temps are likely readable textures
                    // unless they were Graph created
                    if ((ref->m_attachment->m_outputTexture->GetFlags() & Texture::Flag_Graph) == 0)
                        nextLayout = TextureLayout_Read;
                }
                ref->m_nextLayout = nextLayout;
                #endif
            }
        }
    }

    if (dumpGraphViz)
    {
        gv.Stop();
        dumpGraphViz = false;
    }
}

// this feels uncomfortably similar to code at the top of VulkanPass.cpp
void Graph::Attach_DebugDumpNeedNextOutputs()
{
    #ifdef DEBUG_DUMP_NEED_NEXT_OUTPUTS
    struct Helper
    {
        static const char* GetTextureLayoutName(TextureLayout layout)
        {
            switch (layout)
            {
            case TextureLayout_Read:        return "R-";
            case TextureLayout_Write:       return "-W";
            case TextureLayout_ReadWrite:   return "RW";
            case num_TextureLayout:         return "--";
            }
            assert(false);
            return "<error>";
        }

        static void DumpAttachmentRef(const char* type, AttachmentRef* ref)
        {
            char descr[256];
            sprintf_s(descr, "%s (mipIndex=%d layerIndex=%d)",
                ref->m_attachment->m_name.c_str(),
                ref->m_viewData.m_mipIndex,
                ref->m_viewData.m_layerIndex);

            Log("- %s:%50s NEED:%s NEXT:%s\n", 
                type,
                descr,
                GetTextureLayoutName(ref->m_needLayout), 
                GetTextureLayoutName(ref->m_nextLayout));
        }
    };

    Log("NEW FRAME\n");
    for (GraphPass* pass : m_passes)
    {
        Log("%s\n", pass->m_name.c_str());
        for (size_t i = 0; i < pass->m_numAttachmentRefsIncludingTemps; ++i)
        {
            AttachmentRef* ref = &pass->m_attachmentRefs[i];
            Helper::DumpAttachmentRef("IN ", ref);
        }
        for (AttachmentRef* ref : pass->m_outputs)
        {
            Helper::DumpAttachmentRef("OUT", ref);
        }
    }
#endif
}

// TODO: move function to match call order?
void Graph::Attach_SetCanBindAsInputFlags()
{
    for (GraphPass* pass : m_passes)
    {
        Texture* firstOutput = pass->m_outputs[0]->m_attachment->m_outputTexture;

        for (const AttachmentRef* attachmentRef : pass->m_outputs)
        {
            const Attachment* attachment = attachmentRef->m_attachment;

            assert(
                attachment->m_outputTexture->GetWidth() == firstOutput->GetWidth() &&
                attachment->m_outputTexture->GetHeight() == firstOutput->GetHeight());
        }

        for (AttachmentRef* attachmentRef : pass->m_passInputs)
        {
            const Attachment* attachment = attachmentRef->m_attachment;
            bool hasSwizzle = attachment->m_outputTexture->GetFlags() & Texture::Flag_HasSwizzle;

            if (attachment->m_outputTexture->GetWidth() == firstOutput->GetWidth() &&
                attachment->m_outputTexture->GetHeight() == firstOutput->GetHeight() &&
                hasSwizzle == false)
            {
                attachmentRef->m_flags |= AttachmentRef::Flag_CanBindAsInput;
            }
            else
            {
                attachment = attachment; // breakpoint
            }
        }
    }
}

void Graph::Attach_CreateRenderTargets(Device* device)
{
    for (Attachment* attachment : m_attachments)
    {
        assert(attachment->m_type == GraphBuilder::OutputType::CPU || attachment->m_depth == 1);

        switch (attachment->m_type)
        {
        case GraphBuilder::OutputType::Present:
            assert(attachment->m_numMips == 1);
            attachment->m_outputTexture = device->CreateBackBufferRenderTarget(
                attachment->m_name,
                attachment->m_width,
                attachment->m_height);
            break;

        case GraphBuilder::OutputType::Depth:
            assert(attachment->m_numMips == 1);
            attachment->m_outputTexture = device->CreateDepthBuffer(
                attachment->m_name,/*ResourceName("DepthStencil"),*/
                attachment->m_width,
                attachment->m_height,
                attachment->m_numMips,
                attachment->m_numLayers);
            break;

        case GraphBuilder::OutputType::CPU:
            attachment->m_outputTexture = device->CreateRenderTarget(
                attachment->m_name,
                attachment->m_width,
                attachment->m_height,
                attachment->m_depth,
                attachment->m_renderTargetFormat,
                attachment->m_numMips,
                1,
                true);
            attachment->m_stagingTexture = device->CreateStagingTextureToWrite(attachment->m_outputTexture);
            break;

        case GraphBuilder::OutputType::Default:
            attachment->m_outputTexture = device->CreateRenderTarget(
                attachment->m_name,
                attachment->m_width,
                attachment->m_height,
                1,
                attachment->m_renderTargetFormat,
                attachment->m_numMips,
                attachment->m_numLayers);
            break;
        }

        assert(attachment->m_outputTexture);
        attachment->m_outputTexture->SetGraphOwned();
    }
}

void Graph::Attach_AttachPasses(Device* device)
{
    for (GraphPass* pass : m_passes)
        pass->Attach(device);
}

void Graph::Detach(Device* device)
{
    for (GraphNode* node : m_nodes)
    {
        node->Detach(device);
    }

    for (GraphPass* pass : m_passes)
        pass->Detach(device);

    //delete m_depthStencil;
    //m_depthStencil = nullptr;

    for (Attachment* attachment : m_attachments)
    {
        bool deleteTexture = true;

#ifdef VULKAN
#else
        // nasty workaround because dx11's Device::CreateBackBufferRenderTarget() returns the existing back buffer << TODO: fix with CreateBackBuffer() returns a 'bool& created'
        if (attachment->IsPresent())
            deleteTexture = false;
#endif

        if (deleteTexture)
        {
            TextureManager::Free(attachment->m_outputTexture);

            if (attachment->m_stagingTexture)
                TextureManager::Free(attachment->m_stagingTexture);
        }

        delete attachment;
    }
    m_attachments.clear();

    for (GraphPass* pass : m_passes)
        delete pass;
    m_passes.clear();

    m_attached = false;
}

void Graph::Begin(Device* device)
{
    assert(m_attached);

    // VULKAN_DUMP_PER_FRAME_IMAGE_REFERENCES
    //Log("Graph::Begin()\n");

#ifdef DEBUG_USE_OBJECT_NAMES
    device->PushDebugEvent(m_name.c_str());
#endif

    // set enabled flags from owner (and handle one-shot)
    for (GraphPass* pass : m_passes)
    {
        bool enabled = pass->m_ownerNode->m_enabled;

        if (pass->m_flags & GraphPass::Flag_OneShot)
        {
            if (pass->m_renderCount > 0)
                pass->m_renderCount--;
            else
                enabled = false;
        }

        pass->m_isEnabled = enabled;
    }

    // reset temp related things
    m_tempAttachments.clear();
    m_tempAttachments.reserve(MaxTempAttachments);
    for (GraphPass* pass : m_passes)
    {
        pass->m_numAttachmentRefsIncludingTemps = pass->m_numAttachmentRefs;

        std::vector<AttachmentRef*>& passInputs = pass->m_passInputs;
        for (std::vector<AttachmentRef*>::iterator iter = passInputs.begin(); iter != passInputs.end();)
            if ((*iter)->m_flags & AttachmentRef::Flag_IsTempInput)
                iter = passInputs.erase(iter);
            else
                ++iter;
    }

    // update all Passes (this may update their enabled state)
    std::vector<bool> writtenAttachments(m_attachments.size());
    GraphNode::TemplateData templateData;
    templateData.m_width = device->GetWidth();
    templateData.m_height = device->GetHeight();

    for (GraphNode* node : m_nodes)
        node->Update(templateData);

    // apply m_externalEnabledFlagPtr, if exists
    for (GraphPass* pass : m_passes)
        if (pass->m_externalEnabledFlagPtr)
            pass->m_isEnabled &= *pass->m_externalEnabledFlagPtr;

    // mark attachments which have been written to
    for (GraphPass* pass : m_passes)
    {
        if (pass->m_isEnabled)
        {
            for (AttachmentRef* ref : pass->m_outputs)
            {
                int attachmentIndex = FindAttachmentInArray(m_attachments, ref->m_attachment);
                writtenAttachments[attachmentIndex] = true;
            }
        }
    }

    // full recalculate of GraphPass state
    {
        #ifdef PROFILE_LOG_RECALC_TIME
        Timer timer;
        #endif

        // TODO: it's confusing to have Attach_ in these function names :P
        Attach_SetDynamicPassInputs();
        Attach_SetNextLayoutsFromNeedLayouts();

        #ifdef PROFILE_LOG_RECALC_TIME
        Log("Graph dynamic update: %f ms\n", timer.Update() * 1000.0f);
        #endif
    }

    // allow graph passes to add transitions (this should probably move into a function as it's huge)
    // note: this is only intended for debug situations, so it's not a huge deal if this process isn't optimal
    bool addedTransitions = false;
    for (GraphNode* node : m_nodes)
    {
        if (node->MayNeedAdditionalTransitions())
        {
            // gather our graph passes, if only to reduce indent level
            std::vector<GraphPass*> passes;
            for (GraphPass* pass : m_passes)
                if (pass->m_ownerNode == node)
                    passes.push_back(pass);

            // per graph pass
            intptr_t passIndex = 0;
            for (GraphPass* pass : passes)
            {
                // gather attachments
                std::vector<Texture*> inputTextures, outputTextures;

                for (const AttachmentRef* attachmentRef : pass->m_passInputs)
                    inputTextures.push_back(attachmentRef->m_attachment->m_outputTexture); // m_outputTexture is a very weird name :P
                for (const AttachmentRef* attachmentRef : pass->m_outputs)
                    outputTextures.push_back(attachmentRef->m_attachment->m_outputTexture);

                // get whatever additional transitions it might need
                std::vector<GraphNode::AdditionalTransition> additionalTransitions;
                node->GetAdditionalTransitions(pass, inputTextures, outputTextures, additionalTransitions);

                if (additionalTransitions.size())
                {
                    addedTransitions = true;

                    // build attachments from additionalTransitions (current use case is just USE_RENDER_PASS_FOR_INPUT) #attachmenthell
                    for (const GraphNode::AdditionalTransition& transition : additionalTransitions)
                    {
                        // find attachment
                        Attachment* attachment = nullptr;
                        int flags = AttachmentRef::Flag_IsTempInput;

                        if (transition.m_texture)
                        {
                            Texture* texture = transition.m_texture;
                            const char* name = texture->GetName().c_str();

                            // texture was supplied
                            // it may already be an attachment (used somewhere in the pass system)
                            attachment = Attach_FindAttachmentByName(name, nullptr, nullptr);
                            if (attachment)
                            {
                                // if attachment is in a pass which isn't enabled (hasn't been written to)
                                // treat it as a new attachment (or its won't have had layouts set by any RenderPass)
                                int attachmentIndex = FindAttachmentInArray(m_attachments, attachment);
                                if (!writtenAttachments[attachmentIndex])
                                    attachment = nullptr;
                            }
                            if (!attachment)
                            {
                                // or it could just be another texture registered with the game
                                // so create a temp attachment
                                Attachment newAttachment(transition.m_texture->GetName().c_str());
                                newAttachment.m_outputTexture = transition.m_texture;
                                newAttachment.m_width = transition.m_texture->GetWidth();
                                newAttachment.m_height = transition.m_texture->GetHeight();
                                assert(m_tempAttachments.size() < MaxTempAttachments); // exceeded reserve()d array size, this would cause resize which invalidates pointers
                                m_tempAttachments.push_back(newAttachment);
                                attachment = &m_tempAttachments.back();
                                flags |= AttachmentRef::Flag_IsTempAttachment;
                            }
                        }
                        else if (transition.m_name)
                        {
                            // name was supplied, try to find attachment by name
                            attachment = Attach_FindAttachmentByName(transition.m_name, nullptr, nullptr);
                            if (attachment == nullptr)
                            {
                                assert(transition.m_optional);
                                // ignore this transition
                                continue;
                            }
                        }
                        else
                            assert(false);

                        // search its m_attachmentRefs[] to make sure there is no existing reference to this
                        bool found = false;
                        for (int ai = 0; ai < pass->m_numAttachmentRefs; ++ai)
                            if (pass->m_attachmentRefs[ai].m_attachment == attachment)
                                found = true;
                        assertm(!found, "pass \'%s\' attempting an additional transition on \'%s\', which is already one of it\'s attachments", node->m_name, attachment->m_name.c_str());

                        // allocate a new AttachmentRef
                        // most of the members won't be used as it
                        // - isn't an output
                        // - won't be part of the Material we create
                        assert(pass->m_numAttachmentRefsIncludingTemps < GraphPass::MaxAttachmentRefs);
                        AttachmentRef& ref = pass->m_attachmentRefs[pass->m_numAttachmentRefsIncludingTemps++];
                        ref = AttachmentRef();
                        ref.m_samplerName = transition.m_samplerName;
                        ref.m_attachment = attachment;
                        ref.m_viewData = transition.m_viewData;
                        ref.m_needLayout = TextureLayout_Read;
                        ref.m_loadOp = LoadOp::Load;
                        ref.m_flags = flags;

                        // add it to m_passInputs[]
                        pass->m_passInputs.push_back(&ref);
                    }
                }

                passIndex++;
            }
        }
    }

    // re-run the which sets 'next layout' on each pass ready for subsequent passes 
    if (addedTransitions)
        Attach_SetNextLayoutsFromNeedLayouts();

    // optionally debug log, after all possible calls to Attach_SetNextLayoutsFromNeedLayouts() have been made
    Attach_DebugDumpNeedNextOutputs();

    // decide if we need to rebuild anything for the new state
    for (GraphPass* pass : m_passes)
    {
        uint32_t stateHash = pass->CalculateStateHash();

        if (pass->m_isEnabled == false)
            continue;

        //if (stateHash != pass->m_stateHash) << tbh as this is now generally just a key lookup, we're not saving much
        {
            pass->SetStateHash(device, stateHash);
        }
    }

    // update the buffers, but don't touch the dirty flags
    // a UniformData may be used by multiple Passes and they all need to update their internal buffers
    for (GraphPass* pass : m_passes)
        if (pass->m_isEnabled)
            pass->UpdateBuffers(device);

    // now all have been updated, clear the flags
    for (GraphPass* pass : m_passes)
        if (pass->m_isEnabled)
            pass->ClearDirtyFlags();
}

void Graph::PostProcessAndEnd(Device* device)
{
    GraphNode* currNode = nullptr;

    for (size_t passIndex = 0; passIndex < m_passes.size(); ++passIndex)
    {
        GraphPass* pass = m_passes[passIndex];

        GraphNode* nextNode = pass->m_ownerNode;
        if (currNode != pass->m_ownerNode)
        {
            if (currNode)
                EndNode(device, currNode);

            BeginNode(device, nextNode);
            currNode = nextNode;
        }

        if (pass->m_isEnabled)
        {
            pass->Begin(device);
            pass->Render(device);
            pass->End(device);
        }
    }

    if (currNode)
        EndNode(device, currNode);

#ifdef DEBUG_USE_OBJECT_NAMES
    device->PopDebugEvent();
#endif
}

void Graph::BeginNode(Device* device, GraphNode* node)
{
    device->WriteMarker(node->GetName());
    device->PushDebugEvent(node->GetName());
    node->Begin(device);
}

void Graph::EndNode(Device* device, GraphNode* node)
{
    node->End(device);
    device->PopDebugEvent();
}
