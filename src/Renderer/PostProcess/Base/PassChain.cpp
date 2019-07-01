#include "stdafx.h"
#include "Renderer/PostProcess/Base/PassChain.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Device.h"

PassChain::PassChain(const ResourceName& name)
    : m_name(name.m_text)
    , m_attached(false)
{
}

PassChain::~PassChain()
{
    for (PostProcess* postProcess : m_postProcess)
        delete postProcess;
}

void PassChain::Attach(Device* device)
{
    //Attach_CreateDepthStencil(device);

    PostProcess::TemplateData templateData;
    templateData.m_width = device->GetWidth();
    templateData.m_height = device->GetHeight();

    Pass* sourcePass = nullptr;
    for (PostProcess* postProcess : m_postProcess)
    {
        postProcess->Attach(device);
        postProcess->AttachToPassChain(this);

        if (postProcess->IsEnabled())
        {
            postProcess->Update(templateData);

            sourcePass = Attach_AddPostProcess(device, postProcess, sourcePass);
        }
    }

    Attach_SetPresentFlags();
    Attach_SetTransitionToWriteFlags();
    Attach_CreateRenderTargets(device);
    Attach_SetCanBindAsInputFlags();
    Attach_CreateRenderPasses(device);

    m_attached = true;
}

//void PassChain::Attach_CreateDepthStencil(Device* device)
//{
//    m_depthStencil = device->CreateDepthBuffer(ResourceName("DepthStencil"), device->GetWidth(), device->GetHeight());
//}

Pass* PassChain::Attach_AddPostProcess(Device* device, PostProcess* postProcess, Pass* sourcePass)
{
    assert(!m_attached);

    PostProcess::TemplateData templateData;
    templateData.m_width  = device->GetWidth();
    templateData.m_height = device->GetHeight();

    std::vector<PostProcess::PassSetup> passSetups;
    postProcess->GatherPassSetups(templateData, passSetups);

    Pass* lastOutputPass = sourcePass;
    bool isNewEffect = true;
    size_t numResult = 0;
    for (const PostProcess::PassSetup& passSetup : passSetups)
    {
        Pass* pass = Attach_AddPassSetup(passSetup, lastOutputPass, postProcess, isNewEffect);
        
        if (passSetup.m_isResult)
        {
            numResult++;
            lastOutputPass = pass;
        }

        isNewEffect = false;
    }
    assertm(numResult == 1, "PostProcess did not have exactly one PassSetup with m_isResult set");

    return lastOutputPass;
}

Pass* PassChain::Attach_AddPassSetup(const PostProcess::PassSetup& passSetup, Pass* sourcePass, PostProcess* postProcess, const bool isNewEffect)
{
    Pass* pass = new Pass(passSetup);

    if (isNewEffect)
        pass->m_flags |= Pass::Flag_IsNewEffect;

    pass->m_postProcess = postProcess;
    if (passSetup.m_renderCallbackID != -1)
    {
        pass->m_flags |= Pass::Flag_IsCallbackPass;
        pass->m_postProcessPassID = passSetup.m_renderCallbackID;
    }

    AttachmentRef* depthStencil = nullptr;
    pass->m_outputs.reserve(passSetup.m_outputs.size()); // reserve to avoid vector resize breaking depthStencil address

    bool firstResult = true;
    for (const PostProcess::PassSetup::OutputRef& outputRef : passSetup.m_outputs)
    {
        const char* outputName = outputRef.m_name.c_str();

        Attachment* attachment = Attach_FindAttachmentByName(outputName, sourcePass);
        bool isFirstReference = false;
        if (!attachment)
        {
            attachment = new Attachment(outputName); // TODO: should pass below to ctor
            attachment->m_renderTargetFormat = outputRef.m_format;
            attachment->m_width = passSetup.m_width;
            attachment->m_height = passSetup.m_height;
            attachment->m_depth = passSetup.m_depth;
            attachment->m_type = outputRef.m_type;

            m_attachments.push_back(attachment);
            isFirstReference = true;
        }

        AttachmentRef attachmentRef(attachment);

        attachmentRef.m_blendMode = outputRef.m_blendMode;
        attachmentRef.m_needLayout = TextureLayout_Write;

        if (isFirstReference)
            attachmentRef.m_flags |= AttachmentRef::Flag_IsFirstReference;

        pass->m_outputLoadOp = passSetup.m_outputLoadOp;

        if (passSetup.m_isResult && firstResult)
        {
            attachmentRef.m_flags |= AttachmentRef::Flag_IsResult;
            pass->m_flags |= Pass::Flag_IsResult;
            firstResult = false;
        }

        pass->m_outputs.push_back(attachmentRef);

        if (attachment->IsDepth())
        {
            assert(!depthStencil);
            depthStencil = &pass->m_outputs.back();
        }

#ifdef VULKAN
        pass->m_flags |= Pass::Flag_UseRenderPass; // TODO: fixme, hack until i fix transition problems
#else
        if (attachment->m_type != PostProcess::CPU)
            pass->m_flags |= Pass::Flag_UseRenderPass;
#endif
    }

    for (size_t shaderType = 0; shaderType < num_ShaderType; ++shaderType)
    {
        for (const PostProcess::PassSetup::InputRef& inputRef : passSetup.m_inputs[shaderType])
        {
            const char* inputName = inputRef.m_name.c_str();

            switch (inputRef.m_type)
            {
                case PostProcess::PassSetup::InputRef::PassInput:
                {
                    assert(shaderType == ShaderType_Frag);

                    Attachment* attachment = Attach_FindAttachmentByName(inputName, sourcePass);
                    assert(attachment);

                    AttachmentRef attachmentRef(attachment);
                    attachmentRef.m_samplerName = inputRef.m_samplerName;
                    attachmentRef.m_needLayout = TextureLayout_Read;

                    if (depthStencil && attachment->m_name == depthStencil->m_attachment->m_name)
                    {
                        attachmentRef.m_needLayout = TextureLayout_ReadWrite;
                        depthStencil->m_needLayout = TextureLayout_ReadWrite;
                    }

                    pass->m_passInputs.push_back(attachmentRef);
                }
                break;

                case PostProcess::PassSetup::InputRef::File:
                {
                    FileInput fileInput;

                    fileInput.m_filename = inputRef.m_name;
                    fileInput.m_forceLinear = inputRef.m_forceLinear;

                    pass->m_fileInputs[shaderType].push_back(fileInput);
                }
                break;
            }
        }
    }

    m_passes.push_back(pass);
    return pass;
}

Attachment* PassChain::Attach_FindAttachmentByName(const char* findAttachmentName, Pass* sourcePass)
{
    if (!strcmp(findAttachmentName, "source"))
    {
        Attachment* ret = nullptr;

        for (AttachmentRef& attachmentRef : sourcePass->m_outputs)
            if (attachmentRef.m_attachment->IsDepth())
                ;
            else
            {
                //assertm(!ret, "source %s has multiple outputs", sourcePass->m_name.c_str());
                //ret = attachmentRef.m_attachment;
                return attachmentRef.m_attachment; // just use the first one :P
            }

        return ret;
    }

    for (Pass* pass : m_passes)
        for (AttachmentRef& attachmentRef : pass->m_outputs)
            if (attachmentRef.m_attachment->m_name == findAttachmentName)
                return attachmentRef.m_attachment;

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
    Pass* lastPass = nullptr;
    for (Pass* pass : m_passes)
        if (pass->m_flags & Pass::Flag_IsResult)
            lastPass = pass;

    assert(lastPass);
    //lastPass->m_flags |= Pass::Flag_IsPresent;

    for (AttachmentRef& attachmentRef : lastPass->m_outputs)
        if (attachmentRef.m_attachment->IsDepth())
            ;
        else
            attachmentRef.m_attachment->m_type = PostProcess::OutputType::Present;
}

void PassChain::Attach_SetTransitionToWriteFlags()
{
    struct AttachmentState
    {
        AttachmentState()
            : m_attachmentRef(nullptr)
        {
        }

        AttachmentRef*  m_attachmentRef;
    };
    std::vector<AttachmentState> attachmentStates;
    attachmentStates.resize(m_attachments.size()); // TODO: this can just be a vector<AttachmentRef> (with clearing)

    for (Pass* pass : m_passes)
    {
        for (AttachmentRef& output : pass->m_outputs)
        {
            size_t attachmentIndex = Attach_FindAttachmentIndex(output.m_attachment);
            AttachmentState& lastState = attachmentStates[attachmentIndex];

            if (lastState.m_attachmentRef)
                lastState.m_attachmentRef->m_nextLayout = output.m_needLayout;

            lastState.m_attachmentRef = &output;
        }

        // TODO: if this logic remains the same, we can share the code
        for (AttachmentRef& input : pass->m_passInputs)
        {
            size_t attachmentIndex = Attach_FindAttachmentIndex(input.m_attachment);
            AttachmentState& lastState = attachmentStates[attachmentIndex];

            if (lastState.m_attachmentRef)
                lastState.m_attachmentRef->m_nextLayout = input.m_needLayout;

            lastState.m_attachmentRef = &input;
        }
    }

    // leave everything in write state for consistency (primarily for VK_STRICT_INITIAL_LAYOUT)
    for (AttachmentState& attachmentState : attachmentStates)
    {
        if (attachmentState.m_attachmentRef)
            attachmentState.m_attachmentRef->m_nextLayout = TextureLayout_Write;
    }
}

// TODO: move function to match call order?
void PassChain::Attach_SetCanBindAsInputFlags()
{
    for (Pass* pass : m_passes)
    {
        Texture* firstOutput = pass->m_outputs[0].m_attachment->m_outputTexture;

        for (const AttachmentRef& attachmentRef : pass->m_outputs)
        {
            const Attachment* attachment = attachmentRef.m_attachment;

            assert(
                attachment->m_outputTexture->GetWidth() == firstOutput->GetWidth() &&
                attachment->m_outputTexture->GetHeight() == firstOutput->GetHeight());
        }

        for (AttachmentRef& attachmentRef : pass->m_passInputs)
        {
            const Attachment* attachment = attachmentRef.m_attachment;
            bool hasSwizzle = attachment->m_outputTexture->GetFlags() & Texture::Flag_HasSwizzle;

            if (attachment->m_outputTexture->GetWidth() == firstOutput->GetWidth() &&
                attachment->m_outputTexture->GetHeight() == firstOutput->GetHeight() &&
                hasSwizzle == false)
            {
                attachmentRef.m_flags |= AttachmentRef::Flag_CanBindAsInput;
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
        assert(attachment->m_type == PostProcess::OutputType::CPU || attachment->m_depth == 1);

        switch (attachment->m_type)
        {
        case PostProcess::OutputType::Present:
            attachment->m_outputTexture = device->CreateBackBufferRenderTarget(
                attachment->m_name,
                attachment->m_width,
                attachment->m_height);
            break;

        case PostProcess::OutputType::Depth:
            attachment->m_outputTexture = device->CreateDepthBuffer(
                attachment->m_name,/*ResourceName("DepthStencil"),*/
                attachment->m_width,
                attachment->m_height);
            break;

        case PostProcess::OutputType::CPU:
            attachment->m_outputTexture = device->CreateRenderTarget(
                attachment->m_name,
                attachment->m_width,
                attachment->m_height,
                attachment->m_depth,
                attachment->m_renderTargetFormat);
            attachment->m_stagingTexture = device->CreateStagingTextureToWrite(attachment->m_outputTexture);
            break;

        case PostProcess::OutputType::Default:
            attachment->m_outputTexture = device->CreateRenderTarget(
                attachment->m_name,
                attachment->m_width,
                attachment->m_height,
                1,
                attachment->m_renderTargetFormat);
            break;
        }

        assert(attachment->m_outputTexture);
    }
}

void PassChain::Attach_CreateRenderPasses(Device* device)
{
    for (Pass* pass : m_passes)
        pass->Attach(device);
}

void PassChain::Detach(Device* device)
{
    for (PostProcess* postProcess : m_postProcess)
    {
        postProcess->AttachToPassChain(nullptr);
        postProcess->Detach();
    }

    for (Pass* pass : m_passes)
        pass->Detach();

    //delete m_depthStencil;
    //m_depthStencil = nullptr;

    for (Attachment* attachment : m_attachments)
    {
        bool deleteTexture = true;

#ifdef VULKAN
#else
        // nasty workaround because dx11's Device::CreateBackBufferRenderTarget() returns the existing back buffer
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

    for (Pass* pass : m_passes)
        delete pass;
    m_passes.clear();

    m_attached = false;
}

void PassChain::UpdateUniformBuffers(Device* device)
{
    // >> TODO: slightly weird placement but it kinda fits the function name
    PostProcess::TemplateData templateData;
    templateData.m_width = device->GetWidth();
    templateData.m_height = device->GetHeight();

    for (PostProcess* postProcess : m_postProcess)
        postProcess->Update(templateData);
    // <<

    // update the buffers, but don't touch the dirty flags
    // a UniformData may be used by multiple Passes and they all need to update their internal buffers
    for (Pass* pass : m_passes)
        pass->UpdateUniformBuffers(device);

    // now all have been updated, clear the flags
    for (Pass* pass : m_passes)
        pass->ClearUniformBufferDirtyFlags();
}

void PassChain::Begin(Device* device)
{
    assert(m_attached);

    device->PushDebugEvent(m_name.c_str());
}

void PassChain::PostProcessAndEnd(Device* device)
{
    PostProcess* currPostProcess = nullptr;

    for (size_t passIndex = 0; passIndex < m_passes.size(); ++passIndex)
    {
        Pass* pass = m_passes[passIndex];

        PostProcess* nextPostProcess = pass->m_postProcess;
        if (currPostProcess != pass->m_postProcess)
        {
            if (currPostProcess)
                End(device, currPostProcess);

            Begin(device, nextPostProcess);
            currPostProcess = nextPostProcess;
        }

        pass->Begin(device);
        pass->Render(device);
        pass->End(device);
    }

    if (currPostProcess)
        End(device, currPostProcess);

    device->PopDebugEvent();
}

void PassChain::Begin(Device* device, PostProcess* postProc)
{
    device->PushDebugEvent(postProc->GetName());
    postProc->Begin(device);
}

void PassChain::End(Device* device, PostProcess* postProc)
{
    postProc->End(device);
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
