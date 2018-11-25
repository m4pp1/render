#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanRenderPass.h"
#include "RenderAPI/Vulkan/Derived/VulkanTexture.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/SwapChain.h"
#include "RenderAPI/Device.h"
#include "System/Log.h"

#define REUSE_RENDER_PASS

std::vector<VulkanRenderPass::SetupToPass> VulkanRenderPass::s_setupToPass;
VkRenderPass VulkanRenderPass::s_vkRenderPass = nullptr;

VulkanRenderPass::VulkanRenderPass(
    const RenderPassSetup& renderPassSetup,
    const SwapChain& swapChain)
    : m_renderPassSetup(renderPassSetup)
    , m_name(renderPassSetup.m_name)
{
    m_vkRenderPass = FindOrCreateRenderPass(renderPassSetup, swapChain);

    Texture* firstOutput = renderPassSetup.m_outputs[0].m_renderTargetSwapTextures[0];
    VkExtent2D extent = { firstOutput->GetWidth(), firstOutput->GetHeight() };

    m_vkFramebuffers.resize(swapChain.GetNum());

    for (size_t swapIndex = 0; swapIndex < swapChain.GetNum(); ++swapIndex)
    {
        // attachment order should match that in CreateRenderPass
        std::vector<VkImageView> attachments;

        for (const RenderPassSetup::Output output : renderPassSetup.m_outputs)
        {
            VulkanTexture* deviceTexture = (VulkanTexture*)output.m_renderTargetSwapTextures[swapIndex];

            attachments.push_back(deviceTexture->m_imageView.vkImageView);
        }

        if (renderPassSetup.m_depthStencil)
        {
            VulkanTexture* deviceDepthStencil = (VulkanTexture*)renderPassSetup.m_depthStencil;
            attachments.push_back(deviceDepthStencil->m_imageView.vkImageView);
        }

        for (const RenderPassSetup::Input& input : renderPassSetup.m_inputs)
        {
            if (input.m_canBindAsInput)
            {
                VulkanTexture* deviceTexture = (VulkanTexture*)input.m_swapTextures[swapIndex];

                attachments.push_back(deviceTexture->m_imageView.vkImageView);
            }
        }

        VkFramebufferCreateInfo framebufferInfo = {};
        framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        framebufferInfo.renderPass = m_vkRenderPass;
        framebufferInfo.attachmentCount = (uint32_t)attachments.size();
        framebufferInfo.pAttachments = attachments.data();
        framebufferInfo.width  = extent.width;
        framebufferInfo.height = extent.height;
        framebufferInfo.layers = 1;

        VK_CHECK(vkCreateFramebuffer(gVulkan.GetVkDevice(), &framebufferInfo, nullptr, &m_vkFramebuffers[swapIndex]));
    }
}

VulkanRenderPass::~VulkanRenderPass()
{
    for (VkFramebuffer& vkFramebuffer : m_vkFramebuffers)
        vkDestroyFramebuffer(gVulkan.GetVkDevice(), vkFramebuffer, nullptr);

#ifdef REUSE_RENDER_PASS
#else
    vkDestroyRenderPass(gVulkan.GetVkDevice(), m_vkRenderPass, nullptr);
#endif
}

#if 0

// i think this is something only relevant to subpasses (which i'm not using at time of writing)
// and it requires input size matches output size, which isn't workable in all cases
#define USE_INPUTS_AS_FRAME_BUFFER_ATTACHMENTS

std::vector<VulkanRenderPass::SetupToPass>  VulkanRenderPass::s_setupToPass;
std::vector<VulkanRenderPass*>              VulkanRenderPass::s_allRenderPass;
bool                                        VulkanRenderPass::s_attached = false;

VulkanRenderPass* VulkanRenderPass::CreateRenderPass(const ResourceName& debugName, const RenderPassSetup& renderPassSetup, VkExtent2D* overrideExtent)
{
    SwapChain& swapChain = gVulkan.m_swapChain;
    VkExtent2D extent = swapChain.GetExtent();

    if (overrideExtent)
        extent = *overrideExtent;

    std::vector<SwapIndexTextureSet> swapIndexTextureSets;
    Texture* depthStencilTexture = nullptr;

    if (renderPassSetup.m_depthStencil)
        depthStencilTexture = new VulkanTexture("DS", extent.width, extent.height, Texture::DepthBuffer);

    // create our 'placeholder textures'
    for (int swapIndex = 0; swapIndex < swapChain.GetNum(); ++swapIndex)
    {
        SwapIndexTextureSet swapIndexTextureSet;

        for (int target = 0; target < renderPassSetup.m_numTarget; ++target)
        {
            char rtName[100];
            sprintf_s(rtName, "%s RT %d", debugName.m_text.c_str(), swapIndex);

            VulkanTexture* targetTexture = new VulkanTexture(rtName, extent.width, extent.height, Texture::RenderTarget);
            swapIndexTextureSet.m_targetTextures.push_back(targetTexture);
        }

        swapIndexTextureSets.push_back(swapIndexTextureSet);
    }

    VulkanRenderPass* renderPass = new VulkanRenderPass(swapIndexTextureSets, depthStencilTexture, swapChain, debugName, renderPassSetup);

    assert(!s_attached);

    return renderPass;
}

VulkanRenderPass::VulkanRenderPass(
    const RenderPassSetup& renderPassSetup,
    const SwapChain& swapChain,
    const ResourceName& debugName)
    : m_renderPassSetup(renderPassSetup)
    , m_vkRenderPass(nullptr)
    , m_name(debugName.m_text)
    , m_vkFormat(swapChain.GetFormat()) // TODO: implement custom formats
    //, m_depthStencil((VulkanTexture*)depthStencilTexture)
    , m_attached(false)
    , m_targetsSwapChain(false)
{
    s_allRenderPass.push_back(this);
    m_vkFrameBuffers.resize(swapChain.GetNum());
}

VulkanRenderPass::~VulkanRenderPass()
{
    if (m_attached)
        Detach(&gVulkan.m_logicalDevice);

    std::vector<VulkanRenderPass*>::iterator iter = std::find(s_allRenderPass.begin(), s_allRenderPass.end(), this);
    assert(iter != s_allRenderPass.end());
    s_allRenderPass.erase(iter);
}
#endif

void VulkanRenderPass::StaticDestroyVkRenderPasses()
{
    for (SetupToPass& setupToPass : s_setupToPass)
        vkDestroyRenderPass(gVulkan.GetVkDevice(), setupToPass.m_vkRenderPass, nullptr);

    s_setupToPass.clear();
}

void VulkanRenderPass::Begin(uint32_t swapIndex, const VkExtent2D& extent, CommandBuffer* commandBuffer)
{
    assertm(m_vkRenderPass, "Begin() called on VulkanRenderPass which has not been Attach()ed");

    gVulkan.MarkerBegin(m_name.c_str());

    VkRenderPassBeginInfo renderPassInfo = {};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassInfo.renderPass = m_vkRenderPass;
    renderPassInfo.framebuffer = m_vkFramebuffers[swapIndex];

    Texture* firstOutput = m_renderPassSetup.m_outputs[0].m_renderTargetSwapTextures[0];
    renderPassInfo.renderArea.offset = { 0, 0 };
    renderPassInfo.renderArea.extent.width  = firstOutput->GetWidth();
    renderPassInfo.renderArea.extent.height = firstOutput->GetHeight();

    std::array<VkClearValue, 2> clearValues = {};
    clearValues[0].color = { Device::s_clearColour[0], Device::s_clearColour[1], Device::s_clearColour[2], Device::s_clearColour[3] };
    clearValues[1].depthStencil = { 1.0f, 0 };

    renderPassInfo.clearValueCount = (uint32_t)(m_renderPassSetup.m_depthStencil ? clearValues.size() : 1);
    renderPassInfo.pClearValues = clearValues.data(); // values for VK_ATTACHMENT_LOAD_OP_CLEAR

    commandBuffer->BeginPass(renderPassInfo);

    commandBuffer->SetViewport(renderPassInfo.renderArea.offset.x, renderPassInfo.renderArea.offset.y, renderPassInfo.renderArea.extent.width, renderPassInfo.renderArea.extent.height);
    commandBuffer->SetScissor( renderPassInfo.renderArea.offset.x, renderPassInfo.renderArea.offset.y, renderPassInfo.renderArea.extent.width, renderPassInfo.renderArea.extent.height);

    s_vkRenderPass = m_vkRenderPass;
}

void VulkanRenderPass::End(CommandBuffer* commandBuffer)
{
    s_vkRenderPass = nullptr;

    commandBuffer->EndPass();

    gVulkan.MarkerEnd();
}

#if 0
void VulkanRenderPass::Attach(LogicalDevice* logicalDevice, const SwapChain& swapChain, const VkExtent2D& extent, const bool isFinal, RenderPass* inputPass, RenderPass* refOutputPass)
{
#if 1
    Log("Pass %s\n", m_name.c_str());

    if (inputPass)
    {
        VulkanRenderPass* deviceInputPass = (VulkanRenderPass*)inputPass;
        VulkanTexture* inputTexture = (VulkanTexture*)(deviceInputPass->GetTargetTextures(0).m_targetTextures[0]);
        Log("- input: %x:%s \n", inputTexture->m_image.vkImage, inputTexture->GetName().c_str());
    }
    else
        Log("- input: none\n");

    if (refOutputPass)
    {
        VulkanRenderPass* deviceRefOutputPass = (VulkanRenderPass*)refOutputPass;
        VulkanTexture* outputTexture = (VulkanTexture*)(deviceRefOutputPass->GetTargetTextures(0).m_targetTextures[0]);
        Log("- output: %x:%s (refOutput)\n", outputTexture->m_image.vkImage, outputTexture->GetName().c_str());
    }
    else if (isFinal)
        Log("- output: swap\n");
    else
    {
        VulkanTexture* outputTexture = (VulkanTexture*)(GetTargetTextures(0).m_targetTextures[0]);
        Log("- output: %x:%s (generated)\n", outputTexture->m_image.vkImage, outputTexture->GetName().c_str());
    }

    if (m_renderPassSetup.m_transitionOutputToRead)
        Log("- transition: SHADER_READ_ONLY_OPTIMAL\n");
    else
        Log("- transition: COLOR_ATTACHMENT_OPTIMAL\n");
#endif

    // actual rule is: inputs cannot be smaller than output
    bool sizesMatch = true;
    if (inputPass)
    {
        for (Texture* input : inputPass->m_swapIndexTextureSets[0].m_targetTextures)
            if (input->GetWidth() != extent.width || input->GetHeight() != extent.height)
                sizesMatch = false;
    }

    RenderPassSetup fullRenderPassSetup(m_renderPassSetup);
    fullRenderPassSetup.m_inputPass = sizesMatch ? inputPass : nullptr;
    fullRenderPassSetup.m_finalPass = isFinal;
    //if (!strcmp(m_name.c_str(), "bloom0-reduce")) // HACK_MOVED
    //    fullRenderPassSetup.m_transitionInputToWrite = true;
    m_vkRenderPass = FindOrCreateRenderPass(fullRenderPassSetup, swapChain);

    m_attachedExtent = extent;

    AttachTextures(logicalDevice, swapChain, extent, isFinal, refOutputPass);

    for(int swapIndex = 0; swapIndex < swapChain.GetNum(); ++swapIndex)
    {
        SwapIndexTextureSet& swapIndexTextureSet = m_swapIndexTextureSets[swapIndex];

        std::vector<VkImageView> attachments;

        for (Texture* target : swapIndexTextureSet.m_targetTextures)
        {
            VulkanTexture* deviceTarget = (VulkanTexture*)target;
            attachments.push_back(deviceTarget->m_imageView.vkImageView);
        }

        if (m_depthStencil)
            attachments.push_back(m_depthStencil->GetVkImageView());

        #ifdef USE_INPUTS_AS_FRAME_BUFFER_ATTACHMENTS
        if (inputPass && sizesMatch)
        {
            for (Texture* input : inputPass->m_swapIndexTextureSets[swapIndex].m_targetTextures)
            {
                VulkanTexture* deviceTarget = (VulkanTexture*)input;
                attachments.push_back(deviceTarget->m_imageView.vkImageView);
            }
        }
        #endif

        VkFramebufferCreateInfo framebufferInfo = {};
        framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        framebufferInfo.renderPass = m_vkRenderPass;
        framebufferInfo.attachmentCount = (uint32_t)attachments.size();
        framebufferInfo.pAttachments = attachments.data();
        framebufferInfo.width = extent.width;
        framebufferInfo.height = extent.height;
        framebufferInfo.layers = 1;

        VK_CHECK(vkCreateFramebuffer(logicalDevice->GetDevice(), &framebufferInfo, nullptr, &m_vkFrameBuffers[swapIndex]));
    }

    m_attached = true;
}

void VulkanRenderPass::Detach(LogicalDevice* logicalDevice)
{
    DetachTextures(logicalDevice);

    for (VkFramebuffer& vkFrameBuffer : m_vkFrameBuffers)
        vkDestroyFramebuffer(gVulkan.GetVkDevice(), vkFrameBuffer, nullptr);

    m_vkRenderPass = nullptr;
    m_attached = false;
}

void VulkanRenderPass::AttachTextures(LogicalDevice* logicalDevice, const SwapChain& swapChain, const VkExtent2D& extent, const bool isFinal, RenderPass* refOutputPass)
{
    if (refOutputPass != nullptr)
        m_depthStencil = (VulkanTexture*)refOutputPass->m_depthStencilTexture;
    else if (m_depthStencil)
        m_depthStencil->CreateDepthBuffer(extent.width, extent.height);

    m_targetsSwapChain = isFinal;

    if (refOutputPass != nullptr)
    {
        for (int swapIndex = 0; swapIndex < swapChain.GetNum(); ++swapIndex)
        {
            SwapIndexTextureSet& swapIndexTextures = m_swapIndexTextureSets[swapIndex];

            for (int targetIndex = 0; targetIndex < swapIndexTextures.m_targetTextures.size(); ++targetIndex)
            {
                VulkanTexture* targetTexture = (VulkanTexture*)(swapIndexTextures.m_targetTextures[targetIndex]);
                VulkanTexture* refTexture = (VulkanTexture*)refOutputPass->m_swapIndexTextureSets[swapIndex].m_targetTextures[targetIndex];

                targetTexture->m_image = refTexture->m_image;
                targetTexture->m_imageView = refTexture->m_imageView;
            }
        }
    }
    else if (m_targetsSwapChain)
    {
        const std::vector<VkImage>& swapChainImages = swapChain.GetSwapChainImages();

        for (int swapIndex = 0; swapIndex < m_swapIndexTextureSets.size(); ++swapIndex)
        {
            SwapIndexTextureSet& swapIndexTextures = m_swapIndexTextureSets[swapIndex];

            assert(swapIndexTextures.m_targetTextures.size() == 1);
            VulkanTexture* targetTexture = (VulkanTexture*)(swapIndexTextures.m_targetTextures[0]);

            targetTexture->m_image.vkImage = swapChainImages[swapIndex];
            targetTexture->m_imageView.Init(logicalDevice->GetDevice(), targetTexture->m_image.vkImage, VK_IMAGE_VIEW_TYPE_2D, swapChain.GetFormat(), VK_IMAGE_ASPECT_COLOR_BIT, 1);
        }
    }
    else
    {
        for (int swapIndex = 0; swapIndex < swapChain.GetNum(); ++swapIndex)
        {
            SwapIndexTextureSet& swapIndexTextures = m_swapIndexTextureSets[swapIndex];

            for (int targetIndex = 0; targetIndex < swapIndexTextures.m_targetTextures.size(); ++targetIndex)
            {
                VulkanTexture* targetTexture = (VulkanTexture*)(swapIndexTextures.m_targetTextures[targetIndex]);

                targetTexture->CreateRenderTarget(extent.width, extent.height, DeviceRenderTargetFormat::DeviceRenderTargetFormat_BackBufferCompatible);
            }
        }
    }
}

// destroy the internal resources but keep the Texture, as things are referring to it
void VulkanRenderPass::DetachTextures(LogicalDevice* logicalDevice)
{
    for (int swapIndex = 0; swapIndex < m_swapIndexTextureSets.size(); ++swapIndex)
    {
        SwapIndexTextureSet& swapIndexTextures = m_swapIndexTextureSets[swapIndex];

        for (Texture* targetTexture : swapIndexTextures.m_targetTextures)
        {
            VulkanTexture* deviceTargetTexture = (VulkanTexture*)targetTexture;

            if (m_targetsSwapChain)
                ;
            else
                deviceTargetTexture->m_image.Done(logicalDevice);
            deviceTargetTexture->m_image.vkImage = nullptr;

            deviceTargetTexture->m_imageView.Done(logicalDevice->GetDevice());
            deviceTargetTexture->m_imageView.vkImageView = nullptr;
        }
    }

    if (m_depthStencil)
        m_depthStencil->InternalClear(&gVulkan.m_logicalDevice, true);
}
#endif

VkRenderPass VulkanRenderPass::FindOrCreateRenderPass(const RenderPassSetup& renderPassSetup, const SwapChain& swapChain)
{
#ifdef REUSE_RENDER_PASS
    // already exists?
    for (const SetupToPass& old : s_setupToPass)
        if (old.m_setup.Matches(renderPassSetup))
            return old.m_vkRenderPass;
#endif

    // no, so create it
    const RenderPassSetup::Output* singleOutput = &renderPassSetup.m_outputs[0]; // lazy shim for now

    // layout to automatically transition to when the render pass finishes (present, as we'll present it to swap chain afterwards)
    VkImageLayout attachmentFinalLayout;
    if (singleOutput->m_isPresent)
    {
        attachmentFinalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    }
    else if (singleOutput->m_transitionToWrite)
    {
        // assumption is 'next operation is write' is exceptional case
        attachmentFinalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    }
    else
    {
        // transition to read by default
        attachmentFinalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    }

    //
    // sub-passes
    // "subsequent rendering operations that depend on the contents of framebuffers in previous passes, for example a sequence of post-processing effects that are applied one after another.
    //  If you group these rendering operations into one render pass, then Vulkan is able to reorder the operations and conserve memory bandwidth for possibly better performance. 
    //  For our very first triangle, however, we'll stick to a single subpass."
    // sub-passes allow us to reuse the buffer and offer better performance than separate passes
    //

    VkSubpassDescription subpass = {};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;

    // these attachments are the targets we'll write to in the fragment shader "layout(location = 0) out vec4 outColor"
    // other attachments
    // - pResolveAttachments: multisample
    // - pDepthStencilAttachment: depth stencil
    // - pPreserveAttachments: unused by this subpass, needs preserving

    int nextAttachmentIndex = 0; // this means we'll get inconsistent numbering, but VkRenderPassCreateInfo.pAttachments[] doesn't seem to allow for 'gaps'

    VkAttachmentReference colorAttachmentRef = {};
    colorAttachmentRef.attachment = nextAttachmentIndex++;
    colorAttachmentRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL; // which layout to have during a subpass that uses this reference
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colorAttachmentRef;

    VkAttachmentReference depthAttachmentRef = {};
    if (renderPassSetup.m_depthStencil)
    {
        depthAttachmentRef.attachment = nextAttachmentIndex++;
        depthAttachmentRef.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        subpass.pDepthStencilAttachment = &depthAttachmentRef;
    }

    std::vector<VkAttachmentReference> inputAttachmentRefs;
    for (const RenderPassSetup::Input& input : renderPassSetup.m_inputs)
    {
        VkAttachmentReference inputAttachmentRef = {};

        if (input.m_canBindAsInput)
        {
            inputAttachmentRef.attachment = nextAttachmentIndex++;
            inputAttachmentRef.layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

            inputAttachmentRefs.push_back(inputAttachmentRef);
        }
    }

    subpass.pInputAttachments = inputAttachmentRefs.data();
    subpass.inputAttachmentCount = (uint32_t)inputAttachmentRefs.size();

    //
    // subpass dependencies (ie. dependencies between subpasses)
    //

    VkSubpassDependency dependency = {};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL; // dependency index (or magic value indicating implicit subpass before/after the render pass)
    dependency.dstSubpass = 0; // first sub-pass

    dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT; // wait for swap chain to finish reading image
    dependency.srcAccessMask = 0;

    dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT; // operations which should wait on this. prevent transition happening until necessary
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    //
    // render pass
    //

    // colour
    VkAttachmentDescription colorAttachment = {};
    colorAttachment.format = swapChain.GetFormat();
    colorAttachment.samples = VK_SAMPLE_COUNT_1_BIT; // no multisample

    switch (singleOutput->m_loadOp)
    {
    case RenderPassSetup::LoadOp_Load:      colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD; break;
    case RenderPassSetup::LoadOp_Clear:     colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; break;
    case RenderPassSetup::LoadOp_DontCare:  colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; break;
    }
    colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;

    if (singleOutput->m_loadOp == RenderPassSetup::LoadOp_Load)
        colorAttachment.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    else
        colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED; // layout the image will have before the render pass begins (undefined, as we clear it)
    colorAttachment.finalLayout = attachmentFinalLayout;

    // input
    std::vector<VkAttachmentDescription> inputAttachments;
    for (const RenderPassSetup::Input& input : renderPassSetup.m_inputs)
    {
        if (input.m_canBindAsInput)
        {
            VkAttachmentDescription inputAttachment = {};
            VulkanTexture* deviceTexture = (VulkanTexture*)input.m_swapTextures[0];

            // possibly we can get the attachment to build its own VkAttachmentDescription?
            inputAttachment.format = deviceTexture->m_image.m_format;
            inputAttachment.samples = VK_SAMPLE_COUNT_1_BIT; // no multisample
            inputAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
            inputAttachment.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            inputAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            inputAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            inputAttachment.initialLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;//VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            inputAttachment.finalLayout = input.m_transitionToWrite ? VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

            inputAttachments.push_back(inputAttachment);
        }
    }

    // depth
    VkAttachmentDescription depthAttachment = {};
    depthAttachment.format = Image::sDepthFormat;
    depthAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
    depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    depthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;			// reckless
    depthAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;	// reckless
    depthAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;	// reckless
    depthAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    depthAttachment.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    // create
    std::vector<VkAttachmentDescription> attachments;
    attachments.push_back(colorAttachment);
    if (renderPassSetup.m_depthStencil)
        attachments.push_back(depthAttachment);
    for(VkAttachmentDescription inputAttachment : inputAttachments)
        attachments.push_back(inputAttachment);

    VkRenderPassCreateInfo renderPassInfo = {};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    renderPassInfo.attachmentCount = (uint32_t)attachments.size();
    renderPassInfo.pAttachments = attachments.data();
    renderPassInfo.subpassCount = 1;
    renderPassInfo.pSubpasses = &subpass;
    renderPassInfo.dependencyCount = 1;
    renderPassInfo.pDependencies = &dependency;

    VkRenderPass vkRenderPass;
    VkResult result = vkCreateRenderPass(gVulkan.m_logicalDevice.GetDevice(), &renderPassInfo, nullptr, &vkRenderPass);
    assert(result == VK_SUCCESS);

#ifdef REUSE_RENDER_PASS
    SetupToPass newSetupToPass;
    newSetupToPass.m_setup = renderPassSetup;
    newSetupToPass.m_vkRenderPass = vkRenderPass;
    s_setupToPass.push_back(newSetupToPass);
#endif

    return vkRenderPass;
}
