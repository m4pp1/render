#include "stdafx.h"
#include "Renderer/Pass/Chain/PassChain.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Device.h"

#define PER_SUBRESOURCE_IS_FIRST_USE_TRACKING

PassChain::PassChain(const ResourceName& name)
    : m_attached(false)
{
#ifdef DEBUG_USE_OBJECT_NAMES
    m_name = name.m_text;
#endif
}

PassChain::~PassChain()
{
    for (Pass* pass : m_passes)
        delete pass;
}

void PassChain::Attach(Device* device)
{
    //Attach_CreateDepthStencil(device);

    Pass::TemplateData templateData;
    templateData.m_width = device->GetWidth();
    templateData.m_height = device->GetHeight();

    SubPass* sourceSubPass = nullptr;
    for (Pass* pass : m_passes)
    {
        pass->Attach(device);
        pass->AttachToPassChain(this);

        if (pass->IsEnabled())
        {
            pass->Update(templateData);

            sourceSubPass = Attach_AddPass(device, pass, sourceSubPass);
        }
    }

    Attach_SetPresentFlags();
    Attach_SetNextLayouts();
    Attach_CreateRenderTargets(device);
    Attach_SetCanBindAsInputFlags();
    Attach_CreateRenderPasses(device);

    m_attached = true;
}

//void PassChain::Attach_CreateDepthStencil(Device* device)
//{
//    m_depthStencil = device->CreateDepthBuffer(ResourceName("DepthStencil"), device->GetWidth(), device->GetHeight());
//}

SubPass* PassChain::Attach_AddPass(Device* device, Pass* pass, SubPass* sourceSubPass)
{
    assert(!m_attached);

    Pass::TemplateData templateData;
    templateData.m_width  = device->GetWidth();
    templateData.m_height = device->GetHeight();

    std::vector<Pass::SubPassSetup> passSetups;
    pass->GatherSubPassSetups(templateData, passSetups);

    SubPass* lastOutputPass = sourceSubPass;
    bool isNewEffect = true;
    size_t numResult = 0;
    for (const Pass::SubPassSetup& passSetup : passSetups)
    {
        SubPass* subPass = Attach_AddPassSetup(passSetup, lastOutputPass, pass, isNewEffect);
        
        if (passSetup.m_isResult)
        {
            numResult++;
            lastOutputPass = subPass;
        }

        isNewEffect = false;
    }
    assertm(numResult == 1, "PostProcess did not have exactly one PassSetup with m_isResult set");

    return lastOutputPass;
}

SubPass* PassChain::Attach_AddPassSetup(const Pass::SubPassSetup& passSetup, SubPass* sourceSubPass, Pass* pass, const bool isNewEffect)
{
    SubPass* subPass = new SubPass(passSetup);

    if (passSetup.m_name == "mainScene-applyLight" ||
        passSetup.m_name == "ssao-calc")
        subPass = subPass;

    if (isNewEffect)
        subPass->m_flags |= SubPass::Flag_IsNewEffect;

    subPass->m_ownerPass = pass;
    if (passSetup.m_renderCallbackID != -1)
    {
        subPass->m_flags |= SubPass::Flag_IsCallbackPass;
        subPass->m_callbackID = passSetup.m_renderCallbackID;
    }

    AttachmentRef* depthStencil = nullptr;
    subPass->m_outputs.reserve(passSetup.m_outputs.size()); // reserve to avoid vector resize breaking depthStencil address

    const DirectX::XMFLOAT4 defaultClearColour = { Device::s_clearColour[0], Device::s_clearColour[1], Device::s_clearColour[2], Device::s_clearColour[3] };
    bool firstResult = true;
    for (const Pass::SubPassSetup::OutputRef& outputRef : passSetup.m_outputs)
    {
        assert(outputRef.m_names.size() == 1);
        const char* outputName = outputRef.m_names[0].c_str();

        Attachment* attachment = Attach_FindAttachmentByName(outputName, sourceSubPass);
        bool isFirstReference = false;
        if (!attachment)
        {
            attachment = new Attachment(outputName); // TODO: should pass below to ctor
            attachment->m_renderTargetFormat = outputRef.m_format;
            attachment->m_width = passSetup.m_width;
            attachment->m_height = passSetup.m_height;
            attachment->m_depth = passSetup.m_depth;
            attachment->m_numMips = outputRef.m_numMips;
            attachment->m_numArray = outputRef.m_numArray;
            attachment->m_type = outputRef.m_type;

            m_attachments.push_back(attachment);
            isFirstReference = true;
        }

        AttachmentRef* attachmentRef = &subPass->m_attachmentRefs[subPass->m_numAttachmentRefs++];

        attachmentRef->m_attachment = attachment;
        attachmentRef->m_viewData = outputRef.m_viewData;
        attachmentRef->m_blendMode = outputRef.m_blendMode;
        attachmentRef->m_needLayout = TextureLayout_Write;
        attachmentRef->m_loadOp = outputRef.m_loadOp;
        attachmentRef->m_clearColour = outputRef.m_useCustomClear ? outputRef.m_customClearColour : defaultClearColour;

        #ifdef PER_SUBRESOURCE_IS_FIRST_USE_TRACKING
        #else
        if (isFirstReference)
            attachmentRef->m_flags |= AttachmentRef::Flag_IsFirstReference;
        #endif

        if (passSetup.m_isResult && firstResult)
        {
            attachmentRef->m_flags |= AttachmentRef::Flag_IsResult;
            subPass->m_flags |= SubPass::Flag_IsResult;
            firstResult = false;
        }

        subPass->m_outputs.push_back(attachmentRef);

        if (attachment->IsDepth())
        {
            assert(!depthStencil);
            depthStencil = attachmentRef;
        }

#ifdef VULKAN
        subPass->m_flags |= SubPass::Flag_UseRenderPass; // TODO: fixme, hack until i fix transition problems
#else
        if (attachment->m_type != Pass::CPU)
            subPass->m_flags |= SubPass::Flag_UseRenderPass;
#endif
    }

    for (size_t shaderType = 0; shaderType < num_ShaderType; ++shaderType)
    {
        for (const Pass::SubPassSetup::InputRef& inputRef : passSetup.m_inputs[shaderType])
        {
            switch (inputRef.m_type)
            {
                case Pass::SubPassSetup::InputRef::PassInput:
                {
                    assert(inputRef.m_names.size() == 1);
                    const char* inputName = inputRef.m_names[0].c_str();

                    assert(shaderType == ShaderType_Frag);

                    Attachment* attachment = Attach_FindAttachmentByName(inputName, sourceSubPass);
                    assertm(attachment, "%s: could not find attachment", inputName);

                    AttachmentRef* attachmentRef;
                    if (depthStencil && attachment->m_name == depthStencil->m_attachment->m_name)
                    {
                        // reuse original output's attachmentRef
                        attachmentRef = depthStencil;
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

                    if (inputRef.m_aspect == Pass::SubPassSetup::InputRef::Stencil)
                        attachmentRef->m_flags |= AttachmentRef::Flag_ReadStencil;

                    subPass->m_passInputs.push_back(attachmentRef);
                }
                break;

                case Pass::SubPassSetup::InputRef::File:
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

    for (const MaterialSetup::CustomSamplerSetup& samplerSetup : passSetup.m_customSamplerSetups)
        subPass->m_customSamplerSetups.push_back(samplerSetup);

    m_subPasses.push_back(subPass);
    return subPass;
}

Attachment* PassChain::Attach_FindAttachmentByName(const char* findAttachmentName, SubPass* sourcePass)
{
    if (!strcmp(findAttachmentName, Pass::SubPassSetup::AttachmentNameSource))
    {
        Attachment* ret = nullptr;

        for (AttachmentRef* attachmentRef : sourcePass->m_outputs)
            if (attachmentRef->m_attachment->IsDepth())
                ;
            else
            {
                //assertm(!ret, "source %s has multiple outputs", sourcePass->m_name.c_str());
                //ret = attachmentRef.m_attachment;
                return attachmentRef->m_attachment; // just use the first one :P
            }

        return ret;
    }

    for (SubPass* subPass : m_subPasses)
        for (AttachmentRef* attachmentRef : subPass->m_outputs)
            if (attachmentRef->m_attachment->m_name == findAttachmentName)
                return attachmentRef->m_attachment;

    return nullptr;
}

size_t PassChain::Attach_FindAttachmentIndex(const Attachment* findAttachment) const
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

void PassChain::Attach_SetPresentFlags()
{
    SubPass* lastSubPass = nullptr;
    for (SubPass* subPass : m_subPasses)
        if (subPass->m_flags & SubPass::Flag_IsResult)
            lastSubPass = subPass;

    assert(lastSubPass);
    //lastSubPass->m_flags |= SubPass::Flag_IsPresent;

    for (AttachmentRef* attachmentRef : lastSubPass->m_outputs)
        if (attachmentRef->m_attachment->IsDepth())
            ;
        else
            attachmentRef->m_attachment->m_type = Pass::OutputType::Present;
}

void PassChain::Attach_SetNextLayouts()
{
    struct AttachmentState
    {
        AttachmentState()
            : m_attachmentRef(nullptr)
        {
            memset(m_used, 0, sizeof(m_used));
        }

        AttachmentRef*  m_attachmentRef;
        #ifdef PER_SUBRESOURCE_IS_FIRST_USE_TRACKING
        bool            m_used[TextureViewData::MaxMips][TextureViewData::MaxArray];
        #endif
    };
    std::vector<AttachmentState> attachmentStates;
    attachmentStates.resize(m_attachments.size()); // TODO: this can just be a vector<AttachmentRef> (with clearing)

    for (SubPass* subPass : m_subPasses)
    {
        for (AttachmentRef* output : subPass->m_outputs)
        {
            size_t attachmentIndex = Attach_FindAttachmentIndex(output->m_attachment);
            AttachmentState& lastState = attachmentStates[attachmentIndex];

            if (lastState.m_attachmentRef)
                lastState.m_attachmentRef->m_nextLayout = output->m_needLayout;

            #ifdef PER_SUBRESOURCE_IS_FIRST_USE_TRACKING
            uint32_t baseMip, numMips, baseLayer, numLayers;
            output->m_viewData.Parse(baseMip, numMips, baseLayer, numLayers);

            if (numMips == TextureViewData::AllMips)
                numMips = output->m_attachment->m_numMips;
            if (numLayers == TextureViewData::AllArray)
                numLayers = output->m_attachment->m_numArray;

            bool anyFirstUse = false;
            for (uint32_t m = baseMip; m < baseMip + numMips; ++m)
            {
                for (uint32_t a = baseLayer; a < baseLayer + numLayers; ++a)
                {
                    bool& used = lastState.m_used[m][a];
                    assert(m < TextureViewData::MaxMips && a < TextureViewData::MaxArray);

                    if (!used)
                        anyFirstUse = true;

                    used = true;
                }
            }

            if (anyFirstUse)
                output->m_flags |= AttachmentRef::Flag_IsFirstReference;
            #endif

            lastState.m_attachmentRef = output;
        }

        // TODO: if this logic remains the same, we can share the code
        for (AttachmentRef* input : subPass->m_passInputs)
        {
            size_t attachmentIndex = Attach_FindAttachmentIndex(input->m_attachment);
            AttachmentState& lastState = attachmentStates[attachmentIndex];

            if (lastState.m_attachmentRef)
                lastState.m_attachmentRef->m_nextLayout = input->m_needLayout;

            lastState.m_attachmentRef = input;
        }
    }

    // set final m_nextLayout for all attachments
    for (AttachmentState& attachmentState : attachmentStates)
    {
        if (attachmentState.m_attachmentRef)
        {
            #ifdef VK_ALL_TEXTURES_START_UNDEFINED
            // copy m_needLayout to m_nextLayout
            attachmentState.m_attachmentRef->m_nextLayout = attachmentState.m_attachmentRef->m_needLayout;
            #else
            // leave everything in write state for consistency (primarily for VK_STRICT_INITIAL_LAYOUT)
            attachmentState.m_attachmentRef->m_nextLayout = TextureLayout_Write;
            #endif
        }
    }
}

// TODO: move function to match call order?
void PassChain::Attach_SetCanBindAsInputFlags()
{
    for (SubPass* subPass : m_subPasses)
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

void PassChain::Attach_CreateRenderTargets(Device* device)
{
    for (Attachment* attachment : m_attachments)
    {
        assert(attachment->m_type == Pass::OutputType::CPU || attachment->m_depth == 1);

        switch (attachment->m_type)
        {
        case Pass::OutputType::Present:
            assert(attachment->m_numMips == 1);
            attachment->m_outputTexture = device->CreateBackBufferRenderTarget(
                attachment->m_name,
                attachment->m_width,
                attachment->m_height);
            break;

        case Pass::OutputType::Depth:
            assert(attachment->m_numMips == 1);
            attachment->m_outputTexture = device->CreateDepthBuffer(
                attachment->m_name,/*ResourceName("DepthStencil"),*/
                attachment->m_width,
                attachment->m_height);
            break;

        case Pass::OutputType::CPU:
            attachment->m_outputTexture = device->CreateRenderTarget(
                attachment->m_name,
                attachment->m_width,
                attachment->m_height,
                attachment->m_depth,
                attachment->m_renderTargetFormat,
                attachment->m_numMips);
            attachment->m_stagingTexture = device->CreateStagingTextureToWrite(attachment->m_outputTexture);
            break;

        case Pass::OutputType::Default:
            attachment->m_outputTexture = device->CreateRenderTarget(
                attachment->m_name,
                attachment->m_width,
                attachment->m_height,
                1,
                attachment->m_renderTargetFormat,
                attachment->m_numMips,
                attachment->m_numArray);
            break;
        }

        assert(attachment->m_outputTexture);
    }
}

void PassChain::Attach_CreateRenderPasses(Device* device)
{
    for (SubPass* subPass : m_subPasses)
        subPass->Attach(device);
}

void PassChain::Detach(Device* device)
{
    for (Pass* pass : m_passes)
    {
        pass->AttachToPassChain(nullptr);
        pass->Detach();
    }

    for (SubPass* subPass : m_subPasses)
        subPass->Detach();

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

    for (SubPass* subPass : m_subPasses)
        delete subPass;
    m_subPasses.clear();

    m_attached = false;
}

void PassChain::UpdateUniformBuffers(Device* device)
{
    // >> TODO: slightly weird placement but it kinda fits the function name
    Pass::TemplateData templateData;
    templateData.m_width = device->GetWidth();
    templateData.m_height = device->GetHeight();

    for (Pass* pass : m_passes)
        pass->Update(templateData);
    // <<

    // update the buffers, but don't touch the dirty flags
    // a UniformData may be used by multiple Passes and they all need to update their internal buffers
    for (SubPass* subPass : m_subPasses)
        subPass->UpdateBuffers(device);

    // now all have been updated, clear the flags
    for (SubPass* subPass : m_subPasses)
        subPass->ClearDirtyFlags();
}

void PassChain::Begin(Device* device)
{
    assert(m_attached);

#ifdef DEBUG_USE_OBJECT_NAMES
    device->PushDebugEvent(m_name.c_str());
#endif
}

void PassChain::PostProcessAndEnd(Device* device)
{
    Pass* currPass = nullptr;

    for (size_t passIndex = 0; passIndex < m_subPasses.size(); ++passIndex)
    {
        SubPass* subPass = m_subPasses[passIndex];

        Pass* nextPass = subPass->m_ownerPass;
        if (currPass != subPass->m_ownerPass)
        {
            if (currPass)
                EndPass(device, currPass);

            BeginPass(device, nextPass);
            currPass = nextPass;
        }

        subPass->Begin(device);
        subPass->Render(device);
        subPass->End(device);
    }

    if (currPass)
        EndPass(device, currPass);

#ifdef DEBUG_USE_OBJECT_NAMES
    device->PopDebugEvent();
#endif

    for (Attachment* attachment : m_attachments)
        device->SetLastUseOfRenderTargetInFrame(attachment->m_outputTexture);
}

void PassChain::BeginPass(Device* device, Pass* pass)
{
    device->WriteMarker(pass->GetName());
    device->PushDebugEvent(pass->GetName());
    pass->Begin(device);
}

void PassChain::EndPass(Device* device, Pass* pass)
{
    pass->End(device);
    device->PopDebugEvent();
}

void PassChain::EnableToggled()
{
    Device* device = Device::Get();
    Detach(device);
    Attach(device);
}

/*Texture* PassChain::GetTexture(const std::string& name) const
{
    for (const Attachment* attachment : m_attachments)
        if (attachment->m_name == name)
            return attachment->m_texture;

    return nullptr;
}*/
