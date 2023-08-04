#include "stdafx.h"
#include "Renderer/Pass/Base/Graph.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Device.h"
#include "System/Log.h"
#include "System/Timer.h"

//#define DEBUG_DUMP_NEED_NEXT_OUTPUTS
//#define PROFILE_LOG_RECALC_TIME

const size_t MaxTempAttachments = 8; // arbitrary number, just need a fixed size array

Graph::Graph(const ResourceName& name)
    : m_attached(false)
{
#ifdef DEBUG_USE_OBJECT_NAMES
    m_name = name.m_text;
#endif
}

Graph::~Graph()
{
    for (GraphNode* pass : m_passes)
        delete pass;
}

void Graph::Attach(Device* device)
{
    //Attach_CreateDepthStencil(device);

    GraphNode::TemplateData templateData;
    templateData.m_width = device->GetWidth();
    templateData.m_height = device->GetHeight();

    GraphPass* sourceSubPass = nullptr;
    for (GraphNode* pass : m_passes)
    {
        pass->Attach(device);
        pass->AttachToPassChain(this);

        //if (pass->IsEnabled()) // TODO: #StaticPassRelic
            sourceSubPass = Attach_AddPass(device, pass, sourceSubPass);
    }

    Attach_SetPresentFlags();
    Attach_CreateRenderTargets(device);
    Attach_SetCanBindAsInputFlags();
    Attach_AttachSubPasses(device);

    m_attached = true;
}

//void Graph::Attach_CreateDepthStencil(Device* device)
//{
//    m_depthStencil = device->CreateDepthBuffer(ResourceName("DepthStencil"), device->GetWidth(), device->GetHeight());
//}

GraphPass* Graph::Attach_AddPass(Device* device, GraphNode* pass, GraphPass* sourceSubPass)
{
    assert(!m_attached);

    // this gets the scaled resolution, ultimately we may need something like Pass::GetNeedsNativeResolution() to force this
    GraphNode::TemplateData templateData;
    templateData.m_width  = device->GetWidth();
    templateData.m_height = device->GetHeight();

    std::vector<GraphNode::SubPassSetup> subPassSetups;
    pass->GatherSubPassSetups(templateData, subPassSetups);

    GraphPass* lastEnabledSubPass = sourceSubPass;
    GraphPass* outputSubPass = nullptr;
    bool isNewEffect = true;
    size_t numResult = 0;
    for (const GraphNode::SubPassSetup& subPassSetup : subPassSetups)
    {
        GraphPass* subPass = Attach_AddSubPassSetup(subPassSetup, sourceSubPass, lastEnabledSubPass, pass, isNewEffect);

        if (subPassSetup.m_isResult)
        {
            numResult++;
            outputSubPass = subPass;
        }

        lastEnabledSubPass = subPass;
        isNewEffect = false;
    }
    assertm(numResult == 1, "PostProcess did not have exactly one PassSetup with m_isResult set");

    return outputSubPass;
}

GraphPass* Graph::Attach_AddSubPassSetup(const GraphNode::SubPassSetup& subPassSetup, GraphPass* sourceSubPass, GraphPass* lastEnabledSubPass, GraphNode* pass, const bool isNewEffect)
{
    GraphPass* subPass = new GraphPass(subPassSetup);

    if (subPassSetup.m_name == "mainScene-applyLight" ||
        subPassSetup.m_name == "ssao-calc")
        subPass = subPass;

    if (isNewEffect)
        subPass->m_flags |= GraphPass::Flag_IsNewEffect;

    subPass->m_ownerPass = pass;
    if (subPassSetup.m_renderCallbackID != -1)
    {
        subPass->m_flags |= GraphPass::Flag_IsCallbackPass;
        subPass->m_callbackID = subPassSetup.m_renderCallbackID;
    }

    subPass->m_externalEnabledFlagPtr = subPassSetup.m_enabledFlagPtr;

    const glm::vec4 defaultClearColour(Device::s_clearColour);
    bool firstResult = true;
    for (const GraphNode::SubPassSetup::OutputRef& outputRef : subPassSetup.m_outputs)
    {
        assert(outputRef.m_names.size() == 1);
        const char* outputName = outputRef.m_names[0].c_str();

        Attachment* attachment = Attach_FindAttachmentByName(outputName, sourceSubPass, lastEnabledSubPass);
        if (!attachment)
        {
            attachment = new Attachment(outputName); // TODO: should pass below to ctor
            attachment->m_renderTargetFormat = outputRef.m_format;
            attachment->m_width = subPassSetup.m_width;
            attachment->m_height = subPassSetup.m_height;
            attachment->m_depth = subPassSetup.m_depth;
            attachment->m_numMips = outputRef.m_numMips;
            attachment->m_numLayers = outputRef.m_numLayers;
            attachment->m_type = outputRef.m_type;

            m_attachments.push_back(attachment);
        }

        AttachmentRef* attachmentRef = &subPass->m_attachmentRefs[subPass->m_numAttachmentRefs++];

        attachmentRef->m_attachment = attachment;
        attachmentRef->m_viewData = outputRef.m_viewData;
        attachmentRef->m_blendMode = outputRef.m_blendMode;
        attachmentRef->m_needLayout = TextureLayout_Write;
        attachmentRef->m_loadOp = outputRef.m_loadOp;
        attachmentRef->m_clearColour = outputRef.m_useCustomClear ? outputRef.m_customClearColour : defaultClearColour;

        if (outputRef.m_blendMode != BlendMode_None)
            assertm(attachmentRef->m_loadOp == GraphNode::LoadOp_Load, "subpass %s output %s specifies a blend mode, but LoadOp isn\'t load", subPassSetup.m_name.c_str(), outputName);

        if (outputRef.m_skipDescriptorWrite)
            attachmentRef->m_flags |= AttachmentRef::Flag_SkipDescriptorWrite;

        if (!strcmp(outputName, GraphNode::SubPassSetup::AttachmentNameSource))
            attachmentRef->m_flags |= AttachmentRef::Flag_ReadsAttachmentSource;

        if (!strcmp(outputName, GraphNode::SubPassSetup::AttachmentNameLastEnabled))
            attachmentRef->m_flags |= AttachmentRef::Flag_ReadsLastEnabledPass;

        if (subPassSetup.m_isResult && firstResult)
        {
            attachmentRef->m_flags |= AttachmentRef::Flag_IsResult;
            subPass->m_flags |= GraphPass::Flag_IsResult;
            firstResult = false;
        }

        subPass->m_outputs.push_back(attachmentRef);

#if 0//def VULKAN << this was breaking deferred lighting
        subPass->m_flags |= SubPass::Flag_UseRenderPass; // TODO: fixme, hack until i fix transition problems
#else
        if (attachment->m_type != GraphNode::CPU)
            subPass->m_flags |= GraphPass::Flag_UseRenderPass;
#endif
    }

    for (size_t shaderType = 0; shaderType < num_ShaderType; ++shaderType)
    {
        for (const GraphNode::SubPassSetup::InputRef& inputRef : subPassSetup.m_inputs[shaderType])
        {
            switch (inputRef.m_type)
            {
                case GraphNode::SubPassSetup::InputRef::PassInput:
                {
                    assert(inputRef.m_names.size() == 1);
                    const char* inputName = inputRef.m_names[0].c_str();

                    assert(shaderType == ShaderType_Frag);

                    Attachment* attachment = Attach_FindAttachmentByName(inputName, sourceSubPass, lastEnabledSubPass);
                    assertm(attachment, "%s: could not find attachment %s", subPassSetup.m_name.c_str(), inputName);

                    // search to see if this has been referenced as an output
                    // (this is really only intended to ensure depthstencils share an AttachmentRef)
                    AttachmentRef* attachmentRef = nullptr;
                    for (int i = 0; i < subPass->m_numAttachmentRefs; ++i)
                    {
                        AttachmentRef* prevAttachmentRef = &subPass->m_attachmentRefs[i];

                        if (prevAttachmentRef->m_attachment == attachment)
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
                        attachmentRef = &subPass->m_attachmentRefs[subPass->m_numAttachmentRefs++];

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

                    if (inputRef.m_aspect == GraphNode::SubPassSetup::InputRef::Stencil)
                        attachmentRef->m_flags |= AttachmentRef::Flag_ReadStencil;

                    if (!strcmp(inputName, GraphNode::SubPassSetup::AttachmentNameSource))
                        attachmentRef->m_flags |= AttachmentRef::Flag_ReadsAttachmentSource;

                    subPass->m_passInputs.push_back(attachmentRef);
                }
                break;

                case GraphNode::SubPassSetup::InputRef::File:
                {
                    FileInput fileInput;

                    fileInput.m_samplerName = inputRef.m_samplerName;
                    fileInput.m_filenames = inputRef.m_names;
                    fileInput.m_forceLinear = inputRef.m_forceLinear;
                    fileInput.m_samplerSetup = inputRef.m_samplerSetup;

                    subPass->m_fileInputs[shaderType].push_back(fileInput);
                }
                break;
            }
        }
    }

    for (const MaterialSetup::CustomSamplerSetup& samplerSetup : subPassSetup.m_customSamplerSetups)
        subPass->m_customSamplerSetups.push_back(samplerSetup);

    m_subPasses.push_back(subPass);
    return subPass;
}

Attachment* Graph::Attach_FindAttachmentByName(const char* findAttachmentName, GraphPass* sourcePass, GraphPass* lastEnabledSubPass)
{
    // check for trivial searches
    GraphPass* subPassToSearch = nullptr;
    if (!strcmp(findAttachmentName, GraphNode::SubPassSetup::AttachmentNameSource))
        subPassToSearch = sourcePass;
    else if (!strcmp(findAttachmentName, GraphNode::SubPassSetup::AttachmentNameLastEnabled))
        subPassToSearch = lastEnabledSubPass;

    if (subPassToSearch != nullptr)
    {
        // chose the first non-depth output from the subpass
        for (AttachmentRef* attachmentRef : subPassToSearch->m_outputs)
            if (attachmentRef->m_attachment->IsDepth() == false)
                return attachmentRef->m_attachment;

        return nullptr;
    }

    // full scan
    for (GraphPass* subPass : m_subPasses)
        for (AttachmentRef* attachmentRef : subPass->m_outputs)
            if (attachmentRef->m_attachment->m_name == findAttachmentName)
                return attachmentRef->m_attachment;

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
    GraphPass* lastSubPass = nullptr;
    for (GraphPass* subPass : m_subPasses)
        if (subPass->m_flags & GraphPass::Flag_IsResult)
            lastSubPass = subPass;

    assert(lastSubPass);
    //lastSubPass->m_flags |= SubPass::Flag_IsPresent;

    for (AttachmentRef* attachmentRef : lastSubPass->m_outputs)
        if (attachmentRef->m_attachment->IsDepth())
            ;
        else
            attachmentRef->m_attachment->m_type = GraphNode::OutputType::Present;
}

// note: m_enabled flags are valid by the point this function is called
void Graph::Attach_SetDynamicSubPassInputs()
{
    // update attachment references
    Attachment* lastResultAttachment = nullptr;
    Attachment* lastSubPassOutputAttachment = nullptr;
    GraphNode* lastPass = nullptr;
    for (GraphPass* subPass : m_subPasses)
    {
        // skip anything disabled
        if (subPass->m_isEnabled == false)
            continue;

        if (subPass->m_ownerPass != lastPass)
        {
            lastSubPassOutputAttachment = nullptr;
            lastPass = subPass->m_ownerPass;
        }

        for (AttachmentRef& ref : subPass->m_attachmentRefs)
        {
            if (ref.m_flags & AttachmentRef::Flag_ReadsAttachmentSource)
            {
                assert(lastResultAttachment);
                ref.m_attachment = lastResultAttachment;
            }

            if (ref.m_flags & AttachmentRef::Flag_ReadsLastEnabledPass)
            {
                assert(lastSubPassOutputAttachment);
                ref.m_attachment = lastSubPassOutputAttachment;
            }
        }

        // next two pieces of logic have some fairly crummy assumptions that the first output isn't depth
        if (subPass->m_flags & GraphPass::Flag_IsResult)
            lastResultAttachment = subPass->m_outputs[0]->m_attachment;

        if (subPass->m_isEnabled)
            lastSubPassOutputAttachment = subPass->m_outputs[0]->m_attachment;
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

void Graph::Attach_SetNextLayoutsFromNeedLayouts()
{
    // reset AttachmentRef state
    for (GraphPass* subPass : m_subPasses)
    {
        for (AttachmentRef& ref : subPass->m_attachmentRefs)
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

    for (GraphPass* subPass : m_subPasses)
    {
        // skip anything disabled
        if (subPass->m_isEnabled == false)
            continue;

        if (subPass->m_name == "debug")
            printf("plap\n");

        // calculate m_needLayout
        for (AttachmentRef* ref : subPass->m_outputs)
        {
            ref->m_needLayout = TextureLayout_Write;
        }

        for (AttachmentRef* ref : subPass->m_passInputs)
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
        for(size_t i = 0; i < subPass->m_numAttachmentRefsIncludingTemps; ++i)
        {
            AttachmentRef* ref = &subPass->m_attachmentRefs[i];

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
            ref->m_viewData.ParseToRange(ref->m_attachment->m_numMips, ref->m_attachment->m_numLayers, baseMip, numMips, baseLayer, numLayers);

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
                    }

                    // when appropriate, set Flag_IsFirstReference (so we know to be be LAYOUT_UNDEFINED)
                    if (savedIsFirstReference == -1)
                        savedIsFirstReference = (int)isFirstReference;
                    else
                        assertm(savedIsFirstReference == isFirstReference, "isFirstReference is inconsistent for range of subresources");
                    
                    if (isFirstReference)
                        ref->m_flags |= AttachmentRef::Flag_IsFirstReference;

                    // finally, update the m_lastRef
                    assert(m < TextureViewData::MaxMips && a < TextureViewData::MaxLayers);
                    attachmentState->m_lastRef[m][a] = ref;
                }
            }
        }
    }

    // set sensible defaults for anything we didn't re-reference
    for (GraphPass* subPass : m_subPasses)
    {
        for (size_t i = 0; i < subPass->m_numAttachmentRefsIncludingTemps; ++i)
        {
            AttachmentRef* ref = &subPass->m_attachmentRefs[i];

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
}

// this feels uncomfortably similar to code at the top of VulkanRenderPass.cpp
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
    for (SubPass* subPass : m_subPasses)
    {
        Log("%s\n", subPass->m_name.c_str());
        for (size_t i = 0; i < subPass->m_numAttachmentRefsIncludingTemps; ++i)
        {
            AttachmentRef* ref = &subPass->m_attachmentRefs[i];
            Helper::DumpAttachmentRef("IN ", ref);
        }
        for (AttachmentRef* ref : subPass->m_outputs)
        {
            Helper::DumpAttachmentRef("OUT", ref);
        }
    }
#endif
}

// TODO: move function to match call order?
void Graph::Attach_SetCanBindAsInputFlags()
{
    for (GraphPass* subPass : m_subPasses)
    {
        Texture* firstOutput = subPass->m_outputs[0]->m_attachment->m_outputTexture;

        for (const AttachmentRef* attachmentRef : subPass->m_outputs)
        {
            const Attachment* attachment = attachmentRef->m_attachment;

            assert(
                attachment->m_outputTexture->GetWidth() == firstOutput->GetWidth() &&
                attachment->m_outputTexture->GetHeight() == firstOutput->GetHeight());
        }

        for (AttachmentRef* attachmentRef : subPass->m_passInputs)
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
        assert(attachment->m_type == GraphNode::OutputType::CPU || attachment->m_depth == 1);

        switch (attachment->m_type)
        {
        case GraphNode::OutputType::Present:
            assert(attachment->m_numMips == 1);
            attachment->m_outputTexture = device->CreateBackBufferRenderTarget(
                attachment->m_name,
                attachment->m_width,
                attachment->m_height);
            break;

        case GraphNode::OutputType::Depth:
            assert(attachment->m_numMips == 1);
            attachment->m_outputTexture = device->CreateDepthBuffer(
                attachment->m_name,/*ResourceName("DepthStencil"),*/
                attachment->m_width,
                attachment->m_height,
                attachment->m_numMips,
                attachment->m_numLayers);
            break;

        case GraphNode::OutputType::CPU:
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

        case GraphNode::OutputType::Default:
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

void Graph::Attach_AttachSubPasses(Device* device)
{
    for (GraphPass* subPass : m_subPasses)
        subPass->Attach(device);
}

void Graph::Detach(Device* device)
{
    for (GraphNode* pass : m_passes)
    {
        pass->AttachToPassChain(nullptr);
        pass->Detach(device);
    }

    for (GraphPass* subPass : m_subPasses)
        subPass->Detach(device);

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

    for (GraphPass* subPass : m_subPasses)
        delete subPass;
    m_subPasses.clear();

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
    for (GraphPass* subPass : m_subPasses)
    {
        bool enabled = subPass->m_ownerPass->m_enabled;

        if (subPass->m_flags & GraphPass::Flag_OneShot)
        {
            if (subPass->m_renderCount > 0)
                subPass->m_renderCount--;
            else
                enabled = false;
        }

        subPass->m_isEnabled = enabled;
    }

    // reset temp related things
    m_tempAttachments.clear();
    m_tempAttachments.reserve(MaxTempAttachments);
    for (GraphPass* subPass : m_subPasses)
    {
        subPass->m_numAttachmentRefsIncludingTemps = subPass->m_numAttachmentRefs;

        std::vector<AttachmentRef*>& subPassInputs = subPass->m_passInputs;
        for (std::vector<AttachmentRef*>::iterator iter = subPassInputs.begin(); iter != subPassInputs.end();)
            if ((*iter)->m_flags & AttachmentRef::Flag_IsTempInput)
                iter = subPassInputs.erase(iter);
            else
                ++iter;
    }

    // update all Passes (this may update their enabled state)
    std::vector<bool> writtenAttachments(m_attachments.size());
    GraphNode::TemplateData templateData;
    templateData.m_width = device->GetWidth();
    templateData.m_height = device->GetHeight();

    for (GraphNode* pass : m_passes)
        pass->Update(templateData);

    // apply m_externalEnabledFlagPtr, if exists
    for (GraphPass* subPass : m_subPasses)
        if (subPass->m_externalEnabledFlagPtr)
            subPass->m_isEnabled &= *subPass->m_externalEnabledFlagPtr;

    // mark attachments which have been written to
    for (GraphPass* subPass : m_subPasses)
    {
        if (subPass->m_isEnabled)
        {
            for (AttachmentRef* ref : subPass->m_outputs)
            {
                int attachmentIndex = FindAttachmentInArray(m_attachments, ref->m_attachment);
                writtenAttachments[attachmentIndex] = true;
            }
        }
    }

    // full recalculate of SubPass state
    {
        #ifdef PROFILE_LOG_RECALC_TIME
        Timer timer;
        #endif

        // TODO: it's confusing to have Attach_ in these function names :P
        Attach_SetDynamicSubPassInputs();
        Attach_SetNextLayoutsFromNeedLayouts();

        #ifdef PROFILE_LOG_RECALC_TIME
        Log("Graph dynamic update: %f ms\n", timer.Update() * 1000.0f);
        #endif
    }

    // allow subpasses to add transitions (this should probably move into a function as it's huge)
    // note: this is only intended for debug situations, so it's not a huge deal if this process isn't optimal
    bool addedTransitions = false;
    for (GraphNode* pass : m_passes)
    {
        if (pass->MayNeedAdditionalTransitions())
        {
            // gather our subpasses, if only to reduce indent level
            std::vector<GraphPass*> subPasses;
            for (GraphPass* subPass : m_subPasses)
                if (subPass->m_ownerPass == pass)
                    subPasses.push_back(subPass);

            // per subpass
            int subPassIndex = 0;
            for (GraphPass* subPass : subPasses)
            {
                // gather attachments
                std::vector<Texture*> inputTextures, outputTextures;

                for (const AttachmentRef* attachmentRef : subPass->m_passInputs)
                    inputTextures.push_back(attachmentRef->m_attachment->m_outputTexture); // m_outputTexture is a very weird name :P
                for (const AttachmentRef* attachmentRef : subPass->m_outputs)
                    outputTextures.push_back(attachmentRef->m_attachment->m_outputTexture);

                // get whatever additional transitions it might need
                std::vector<GraphNode::AdditionalTransition> additionalTransitions;
                pass->GetAdditionalTransitions(subPassIndex, inputTextures, outputTextures, additionalTransitions);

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
                        for (int ai = 0; ai < subPass->m_numAttachmentRefs; ++ai)
                            if (subPass->m_attachmentRefs[ai].m_attachment == attachment)
                                found = true;
                        assertm(!found, "pass \'%s\' attempting an additional transition on \'%s\', which is already one of it\'s attachments", pass->m_name, attachment->m_name.c_str());

                        // allocate a new AttachmentRef
                        // most of the members won't be used as it
                        // - isn't an output
                        // - won't be part of the Material we create
                        assert(subPass->m_numAttachmentRefsIncludingTemps < GraphPass::MaxAttachmentRefs);
                        AttachmentRef& ref = subPass->m_attachmentRefs[subPass->m_numAttachmentRefsIncludingTemps++];
                        ref = AttachmentRef();
                        ref.m_samplerName = transition.m_samplerName;
                        ref.m_attachment = attachment;
                        ref.m_viewData = transition.m_viewData;
                        ref.m_needLayout = TextureLayout_Read;
                        ref.m_loadOp = GraphNode::LoadOp_Load;
                        ref.m_flags = flags;

                        // add it to m_passInputs[]
                        subPass->m_passInputs.push_back(&ref);
                    }
                }

                subPassIndex++;
            }
        }
    }

    // re-run the which sets 'next layout' on each pass ready for subsequent passes 
    if (addedTransitions)
        Attach_SetNextLayoutsFromNeedLayouts();

    // optionally debug log, after all possible calls to Attach_SetNextLayoutsFromNeedLayouts() have been made
    Attach_DebugDumpNeedNextOutputs();

    // decide if we need to rebuild anything for the new state
    for (GraphPass* subPass : m_subPasses)
    {
        uint32_t stateHash = subPass->CalculateStateHash();

        if (subPass->m_isEnabled == false)
            continue;

        //if (stateHash != subPass->m_stateHash) << tbh as this is now generally just a key lookup, we're not saving much
        {
            subPass->SetStateHash(device, stateHash);
        }
    }

    // update the buffers, but don't touch the dirty flags
    // a UniformData may be used by multiple Passes and they all need to update their internal buffers
    for (GraphPass* subPass : m_subPasses)
        if (subPass->m_isEnabled)
            subPass->UpdateBuffers(device);

    // now all have been updated, clear the flags
    for (GraphPass* subPass : m_subPasses)
        if (subPass->m_isEnabled)
            subPass->ClearDirtyFlags();
}

void Graph::PostProcessAndEnd(Device* device)
{
    GraphNode* currPass = nullptr;

    for (size_t passIndex = 0; passIndex < m_subPasses.size(); ++passIndex)
    {
        GraphPass* subPass = m_subPasses[passIndex];

        GraphNode* nextPass = subPass->m_ownerPass;
        if (currPass != subPass->m_ownerPass)
        {
            if (currPass)
                EndPass(device, currPass);

            BeginPass(device, nextPass);
            currPass = nextPass;
        }

        if (subPass->m_isEnabled)
        {
            subPass->Begin(device);
            subPass->Render(device);
            subPass->End(device);
        }
    }

    if (currPass)
        EndPass(device, currPass);

#ifdef DEBUG_USE_OBJECT_NAMES
    device->PopDebugEvent();
#endif
}

void Graph::BeginPass(Device* device, GraphNode* pass)
{
    device->WriteMarker(pass->GetName());
    device->PushDebugEvent(pass->GetName());
    pass->Begin(device);
}

void Graph::EndPass(Device* device, GraphNode* pass)
{
    pass->End(device);
    device->PopDebugEvent();
}

void Graph::EnableToggled() // TODO: #StaticPassRelic
{
    Device* device = Device::Get();
    Detach(device);
    Attach(device);
}

/*Texture* Graph::GetTexture(const std::string& name) const
{
    for (const Attachment* attachment : m_attachments)
        if (attachment->m_name == name)
            return attachment->m_texture;

    return nullptr;
}*/
