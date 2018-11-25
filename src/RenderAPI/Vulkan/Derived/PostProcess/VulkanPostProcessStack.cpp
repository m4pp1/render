#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/PostProcess/VulkanPostProcessStack.h"
#include "RenderAPI/Vulkan/Derived/VulkanTexture.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Device.h"

VulkanPostProcessStack::VulkanPostProcessStack()
{
}

VulkanPostProcessStack::~VulkanPostProcessStack()
{
    for (PostProcess* postProcess : m_postProcess)
        delete postProcess;
}

Pass* VulkanPostProcessStack::Attach(const SwapChain& swapChain, const bool isMainPass)
{
    Attach_CreateDepthStencil(swapChain);

    Pass* sourcePass = nullptr;
    for (PostProcess* postProcess : m_postProcess)
    {
        postProcess->Update();

        sourcePass = Attach_AddPostProcess(postProcess, sourcePass);
    }

    Attach_SetPresentFlags(isMainPass);
    Attach_SetTransitionToWriteFlags();
    Attach_CreateRenderTargets();
    Attach_CreateRenderPasses();

    return m_passes[0];
}

void VulkanPostProcessStack::Attach_CreateDepthStencil(const SwapChain& swapChain)
{
    m_depthStencil = gVulkan.g_device->CreateDepthBuffer(ResourceName("DepthStencil"), swapChain.GetExtent().width, swapChain.GetExtent().height);
}

Pass* VulkanPostProcessStack::Attach_AddPostProcess(PostProcess* postProcess, Pass* sourcePass)
{
    VkExtent2D extent = gVulkan.m_swapChain.GetExtent();
    PostProcess::TemplateData templateData;
    templateData.m_width = extent.width;
    templateData.m_height = extent.height;

    std::vector<PostProcess::PassSetup> passSetups;
    const char* effectName = postProcess->GatherPassSetups(templateData, passSetups);

    Pass* lastOutputPass = sourcePass;
    bool isNewEffect = true;
    size_t numResult = 0;
    for (const PostProcess::PassSetup& passSetup : passSetups)
    {
        Pass* pass = Attach_AddPassSetup(passSetup, lastOutputPass, isNewEffect);
        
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

Pass* VulkanPostProcessStack::Attach_AddPassSetup(const PostProcess::PassSetup& passSetup, Pass* sourcePass, const bool isNewEffect)
{
    Pass* pass = new Pass(passSetup);

    if (isNewEffect)
        pass->m_flags |= Pass::Flag_IsNewEffect;

    if (passSetup.m_isMainPass)
        pass->m_flags |= Pass::Flag_IsMainPass;

    if (passSetup.m_useDepthStencil)
        pass->m_depthStencil = m_depthStencil;

    for (const char* outputName : passSetup.m_outputs)
    {
        Attachment* attachment = Attach_FindAttachmentByName(outputName, sourcePass);
        bool isFirstReference = false;
        if (!attachment)
        {
            attachment = new Attachment(outputName);
            attachment->m_width = passSetup.m_width;
            attachment->m_height = passSetup.m_height;

            m_attachments.push_back(attachment);
            isFirstReference = true;
        }

        AttachmentRef attachmentRef(attachment);

        if (isFirstReference)
            attachmentRef.m_flags |= AttachmentRef::Flag_IsFirstReference;

        if (passSetup.m_isResult)
        {
            attachmentRef.m_flags |= AttachmentRef::Flag_IsResult;
            pass->m_flags |= Pass::Flag_IsResult;
        }

        pass->m_outputs.push_back(attachmentRef);
    }

    for (const char* inputName : passSetup.m_inputs)
    {
        Attachment* attachment = Attach_FindAttachmentByName(inputName, sourcePass);
        assert(attachment);

        AttachmentRef attachmentRef(attachment);
        pass->m_inputs.push_back(attachmentRef);
    }

    m_passes.push_back(pass);
    return pass;
}

Attachment* VulkanPostProcessStack::Attach_FindAttachmentByName(const char* findAttachmentName, Pass* sourcePass)
{
    if (!strcmp(findAttachmentName, "source"))
    {
        assert(sourcePass->m_outputs.size() == 1);
        return sourcePass->m_outputs[0].m_attachment;
    }

    for (Pass* pass : m_passes)
        for (AttachmentRef& attachmentRef : pass->m_outputs)
            if (attachmentRef.m_attachment->m_name == findAttachmentName)
                return attachmentRef.m_attachment;

    return nullptr;
}

size_t VulkanPostProcessStack::Attach_FindAttachmentIndex(const Attachment* findAttachment) const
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

void VulkanPostProcessStack::Attach_SetPresentFlags(const bool isMainPass)
{
    if (isMainPass)
    {
        Pass* lastPass = nullptr;
        for (Pass* pass : m_passes)
            if (pass->m_flags & Pass::Flag_IsResult)
                lastPass = pass;

        assert(lastPass);
        lastPass->m_flags |= Pass::Flag_IsPresent;

        for (AttachmentRef& attachmentRef : lastPass->m_outputs)
            attachmentRef.m_attachment->m_isPresent = true;
    }
}

void VulkanPostProcessStack::Attach_SetTransitionToWriteFlags()
{
    struct AttachmentState
    {
        enum State { None, Read, Write };

        AttachmentState()
            : m_state(None)
            , m_attachmentRef(nullptr)
        {
        }

        State           m_state;
        AttachmentRef*  m_attachmentRef;
    };
    std::vector<AttachmentState> attachmentStates;
    attachmentStates.resize(m_passes.size());

    for (Pass* pass : m_passes)
    {
        for (AttachmentRef& output : pass->m_outputs)
        {
            size_t attachmentIndex = Attach_FindAttachmentIndex(output.m_attachment);
            AttachmentState& lastState = attachmentStates[attachmentIndex];

            switch (lastState.m_state)
            {
            case AttachmentState::None:
            case AttachmentState::Write:
                break;
            case AttachmentState::Read:
                lastState.m_attachmentRef->m_flags |= AttachmentRef::Flag_TransitionToWrite;
                break;
            }

            lastState.m_state = AttachmentState::Read; // we'll transition all outputs to read by default
            lastState.m_attachmentRef = &output;
        }

        for (AttachmentRef& input : pass->m_inputs)
        {
            size_t attachmentIndex = Attach_FindAttachmentIndex(input.m_attachment);
            AttachmentState& lastState = attachmentStates[attachmentIndex];

            lastState.m_state = AttachmentState::Read;
            lastState.m_attachmentRef = &input;
        }
    }
}

void VulkanPostProcessStack::Attach_SetCanBindAsInputFlags()
{
    for (Pass* pass : m_passes)
    {
        Texture* firstOutput = pass->m_outputs[0].m_attachment->m_textures[0];

        for (const AttachmentRef& attachmentRef : pass->m_outputs)
        {
            const Attachment* attachment = attachmentRef.m_attachment;

            assert(
                attachment->m_textures[0]->GetWidth() == firstOutput->GetWidth() &&
                attachment->m_textures[0]->GetHeight() == firstOutput->GetHeight());
        }

        for (AttachmentRef& attachmentRef : pass->m_inputs)
        {
            const Attachment* attachment = attachmentRef.m_attachment;

            if (attachment->m_textures[0]->GetWidth() == firstOutput->GetWidth() &&
                attachment->m_textures[0]->GetHeight() == firstOutput->GetHeight())
            {
                attachmentRef.m_flags |= AttachmentRef::Flag_CanBindAsInput;
            }
        }
    }
}

void VulkanPostProcessStack::Attach_CreateRenderTargets()
{
    const SwapChain& swapChain = gVulkan.m_swapChain;
    const std::vector<VkImage>& swapChainImages = swapChain.GetSwapChainImages();
    LogicalDevice* logicalDevice = &gVulkan.m_logicalDevice;

    for (Attachment* attachment : m_attachments)
    {
        attachment->m_textures.resize(swapChainImages.size());

        for (size_t swapIndex = 0; swapIndex < swapChainImages.size(); ++swapIndex)
        {
            VulkanTexture* deviceTexture = (VulkanTexture*)gVulkan.g_device->CreateRenderTarget(
                attachment->m_name,
                attachment->m_width,
                attachment->m_height,
                DeviceRenderTargetFormat_BackBufferCompatible);

            // bit weird, but simplest way of doing it
            if (attachment->m_isPresent)
            {
                deviceTexture->InternalClear(logicalDevice, true);

                VkImage vkImage = swapChainImages[swapIndex];

                deviceTexture->m_image.vkImage = vkImage;
                deviceTexture->m_imageView.Init(logicalDevice->GetDevice(), vkImage, VK_IMAGE_VIEW_TYPE_2D, swapChain.GetFormat(), VK_IMAGE_ASPECT_COLOR_BIT, 1);
            }

            attachment->m_textures[swapIndex] = deviceTexture;
        }
    }
}

void VulkanPostProcessStack::Attach_CreateRenderPasses()
{
    for (Pass* pass : m_passes)
        pass->Attach(gVulkan.g_device, gVulkan.m_swapChain);
}

void VulkanPostProcessStack::Detach()
{
    for (Pass* pass : m_passes)
        pass->Detach();

    delete m_depthStencil;
    m_depthStencil = nullptr;

    for (Attachment* attachment : m_attachments)
    {
        for (Texture* texture : attachment->m_textures)
        {
            VulkanTexture* deviceTexture = (VulkanTexture*)texture;

            if (attachment->m_isPresent)
                deviceTexture->m_image.vkImage = nullptr;

            delete texture;
        }
        delete attachment;
    }
    m_attachments.clear();

    for (Pass* pass : m_passes)
        delete pass;
    m_passes.clear();
}

void VulkanPostProcessStack::Render(Device* device, const size_t swapIndex)
{
    for (Pass* pass : m_passes)
    {
        if (pass->m_flags & Pass::Flag_IsMainPass)
        {
            // main pass rendered elsewhere
        }
        else
        {
            pass->Begin(device);
            pass->Render(device, swapIndex);
            pass->End(device);
        }
    }
}
