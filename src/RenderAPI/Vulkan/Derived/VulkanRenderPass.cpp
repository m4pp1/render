#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanRenderPass.h"
#include "RenderAPI/Vulkan/Derived/VulkanTexture.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/SwapChain.h"
#include "RenderAPI/Vulkan/Abstractions/DeferredDestroy.h"
#include "RenderAPI/Device.h"
#include "System/Log.h"

#define REUSE_RENDER_PASS
#define HACK_DEPTH_STENCIL_GENERAL // hack until i can get VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_STENCIL_ATTACHMENT_OPTIMAL working (requires additional transition logic)

std::vector<VulkanRenderPass::SetupToPass> VulkanRenderPass::s_setupToPass;

VulkanRenderPass::VulkanRenderPass(
    const RenderPassSetup& renderPassSetup,
    const SwapChain& swapChain)
    : m_renderPassSetup(renderPassSetup) // it would be preferable to store a pointer to the one in s_setupToPass to avoid duplication, but vector<> usage complicates this
    , m_name(renderPassSetup.m_name)
{
    const SetupToPass* setupToPass = FindOrCreateRenderPass(renderPassSetup, swapChain);
    m_vkRenderPass = setupToPass->m_vkRenderPass;
    m_numNonDepthOutputs = setupToPass->m_numNonDepthOutputs;

    Texture* firstOutput = renderPassSetup.m_outputs[0].m_renderTarget;
    VkExtent2D extent = { firstOutput->GetWidth(), firstOutput->GetHeight() };

    m_vkFramebuffers.resize(swapChain.GetNum());

    for (size_t swapIndex = 0; swapIndex < swapChain.GetNum(); ++swapIndex)
    {
        // attachment order should match that in CreateRenderPass
        std::vector<VkImageView> attachments;

        for (const RenderPassSetup::Output output : renderPassSetup.m_outputs)
        {
            VulkanTexture* deviceTexture = (VulkanTexture*)output.m_renderTarget;
            size_t refSwapIndex = deviceTexture->TranslateSwapIndex(swapIndex);

            attachments.push_back(deviceTexture->GetWVkImageView(refSwapIndex));

            if (swapIndex == 0)
                m_textureTransitions.push_back(TextureTransition(setupToPass->m_transitions[attachments.size()-1], output.m_renderTarget));
        }

        for (const RenderPassSetup::Input& input : renderPassSetup.m_inputs)
        {
            if (input.m_canBindAsInput)
            {
                VulkanTexture* deviceTexture = (VulkanTexture*)input.m_texture;
                size_t refSwapIndex = deviceTexture->TranslateSwapIndex(swapIndex);

                attachments.push_back(deviceTexture->GetRVkImageView(refSwapIndex));

                if (swapIndex == 0)
                    m_textureTransitions.push_back(TextureTransition(setupToPass->m_transitions[attachments.size()-1], input.m_texture));
            }
        }

        if (swapIndex == 0)
            assert(m_textureTransitions.size() == setupToPass->m_transitions.size());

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

    for (const RenderPassSetup::Output output : renderPassSetup.m_outputs)
    {
        VkClearValue clearValue;

        if (output.m_isDepthStencil)
            clearValue.depthStencil = { 1.0f, 0 };
        else
            clearValue.color = { Device::s_clearColour[0], Device::s_clearColour[1], Device::s_clearColour[2], Device::s_clearColour[3] };

        m_clearValues.push_back(clearValue);
    }
}

VulkanRenderPass::~VulkanRenderPass()
{
    for (VkFramebuffer& vkFramebuffer : m_vkFramebuffers)
        DeferredDestroy::Destroy(vkFramebuffer);

#ifdef REUSE_RENDER_PASS
#else
    DeferredDestroy::Destroy(m_vkRenderPass);
#endif
}

void VulkanRenderPass::StaticDestroyVkRenderPasses()
{
    for (SetupToPass& setupToPass : s_setupToPass)
        DeferredDestroy::Destroy(setupToPass.m_vkRenderPass);

    s_setupToPass.clear();
}

void VulkanRenderPass::Begin(uint32_t swapIndex, const VkExtent2D& extent, CommandBuffer* commandBuffer)
{
    gVulkan.MarkerBegin(m_name.c_str());

    for (const TextureTransition& transition : m_textureTransitions)
    {
        VulkanTexture* tex = (VulkanTexture*)transition.m_texture;
        const Image& image = tex->GetCurrentSwapImage();

        #ifdef VK_STRICT_INITIAL_LAYOUT
        assert(image.m_imageLayout == transition.m_from);
        #else
        assert(transition.m_from == VK_IMAGE_LAYOUT_UNDEFINED || image.m_imageLayout == transition.m_from);
        #endif
        
        // slightly lazy, we should do this in End() really
        image.m_imageLayout = transition.m_to;
    }

    VkRenderPassBeginInfo renderPassInfo = {};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassInfo.renderPass = m_vkRenderPass;
    renderPassInfo.framebuffer = m_vkFramebuffers[swapIndex];

    Texture* firstOutput = m_renderPassSetup.m_outputs[0].m_renderTarget;
    renderPassInfo.renderArea.offset = { 0, 0 };
    renderPassInfo.renderArea.extent.width  = firstOutput->GetWidth();
    renderPassInfo.renderArea.extent.height = firstOutput->GetHeight();

    renderPassInfo.clearValueCount = (uint32_t)m_clearValues.size();
    renderPassInfo.pClearValues = m_clearValues.data(); // values for VK_ATTACHMENT_LOAD_OP_CLEAR

    commandBuffer->BeginPass(renderPassInfo);

    commandBuffer->SetViewport(renderPassInfo.renderArea.offset.x, renderPassInfo.renderArea.offset.y, renderPassInfo.renderArea.extent.width, renderPassInfo.renderArea.extent.height);
    commandBuffer->SetScissor( renderPassInfo.renderArea.offset.x, renderPassInfo.renderArea.offset.y, renderPassInfo.renderArea.extent.width, renderPassInfo.renderArea.extent.height);
}

void VulkanRenderPass::End(CommandBuffer* commandBuffer)
{
    commandBuffer->EndPass();

    gVulkan.MarkerEnd();
}

void CRCTexture(RollingCRC& crc, Texture* texture)
{
    VulkanTexture* deviceTexture = (VulkanTexture*)texture;
    crc.Add(deviceTexture->GetDeviceRenderTargetFormat());
}

const VulkanRenderPass::SetupToPass* VulkanRenderPass::FindOrCreateRenderPass(const RenderPassSetup& renderPassSetup, const SwapChain& swapChain) const
{
#ifdef REUSE_RENDER_PASS
    RollingCRC newRollingCRC;
    renderPassSetup.CRC(newRollingCRC);
    uint32_t new_crc32 = newRollingCRC.Get();

    // already exists?
    for (const SetupToPass& old : s_setupToPass)
        if (old.m_crc32 == new_crc32)
            return &old;

    // no, so create it
#endif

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
    // - pPreserveAttachments: unused by this subpass, needs preserving

    int nextAttachmentIndex = 0; // this means we'll get inconsistent numbering, but VkRenderPassCreateInfo.pAttachments[] doesn't seem to allow for 'gaps'

    std::vector<VkAttachmentReference> colorAttachmentRefs;
    VkAttachmentReference depthAttachmentRef = {};
    const RenderPassSetup::Output* depthStencil = nullptr;

    for (const RenderPassSetup::Output& output : renderPassSetup.m_outputs)
    {
        VkAttachmentReference colorAttachmentRef = {};

        if (output.m_isDepthStencil)
        {
            depthAttachmentRef.attachment = nextAttachmentIndex++;
#ifdef HACK_DEPTH_STENCIL_GENERAL
            depthAttachmentRef.layout = VK_IMAGE_LAYOUT_GENERAL;
#else
            depthAttachmentRef.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
#endif
            subpass.pDepthStencilAttachment = &depthAttachmentRef;
            depthStencil = &output;
        }
        else
        {
            colorAttachmentRef.attachment = nextAttachmentIndex++;
            colorAttachmentRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL; // which layout to have during a subpass that uses this reference

            colorAttachmentRefs.push_back(colorAttachmentRef);
        }
    }
    subpass.colorAttachmentCount = (uint32_t)colorAttachmentRefs.size();
    subpass.pColorAttachments = colorAttachmentRefs.data();

    std::vector<VkAttachmentReference> inputAttachmentRefs;
    for (const RenderPassSetup::Input& input : renderPassSetup.m_inputs)
    {
        VkAttachmentReference inputAttachmentRef = {};

        if (input.m_canBindAsInput)
        {
            inputAttachmentRef.attachment = nextAttachmentIndex++;
#ifdef HACK_DEPTH_STENCIL_GENERAL
            inputAttachmentRef.layout = input.m_isDepthStencil ? VK_IMAGE_LAYOUT_GENERAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
#else
            inputAttachmentRef.layout = input.m_isDepthStencil ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
#endif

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
    std::vector<SetupToPass::Transition> transitions;

    // colour/depth (outputs)
    std::vector<VkAttachmentDescription> colorAttachments;
    uint32_t numNonDepthOutputs = 0;

    for (const RenderPassSetup::Output& output : renderPassSetup.m_outputs)
    {
        if (output.m_isDepthStencil)
        {
            // depth (loadOp/StoreOp) & stencil (stencilLoadOp/stencilStoreOp)
            // TODO: we don't always need to (load and) store depth buffer
            VkAttachmentDescription depthAttachment = {};

            depthAttachment.format = Image::sDepthFormat;
            depthAttachment.samples = VK_SAMPLE_COUNT_1_BIT;

            switch (depthStencil->m_loadOp)
            {
            case RenderPassSetup::LoadOp_Load:      depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD; break;
            case RenderPassSetup::LoadOp_Clear:     depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; break;
            case RenderPassSetup::LoadOp_DontCare:  depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; break;
            }
            depthAttachment.stencilLoadOp = depthAttachment.loadOp;

            depthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            depthAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_STORE;

            #ifdef VK_STRICT_INITIAL_LAYOUT
            depthAttachment.initialLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            #else
            if (depthStencil->m_loadOp == RenderPassSetup::LoadOp_Load)
                depthAttachment.initialLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            else
                depthAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            #endif

            // for now we'll mimic normal output behaviour
            if (depthStencil->m_transitionToWrite)
                depthAttachment.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            else
                depthAttachment.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;

#ifdef HACK_DEPTH_STENCIL_GENERAL
            depthAttachment.initialLayout = depthAttachment.finalLayout = VK_IMAGE_LAYOUT_GENERAL;
#endif

            colorAttachments.push_back(depthAttachment);
        }
        else
        {
            VkAttachmentDescription colorAttachment = {};
            VulkanTexture* deviceTexture = (VulkanTexture*)output.m_renderTarget;

            colorAttachment.format = deviceTexture->GetVkFormat();
            colorAttachment.samples = VK_SAMPLE_COUNT_1_BIT; // no multisample

            switch (output.m_loadOp)
            {
            case RenderPassSetup::LoadOp_Load:      colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD; break;
            case RenderPassSetup::LoadOp_Clear:     colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; break;
            case RenderPassSetup::LoadOp_DontCare:  colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; break;
            }
            colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;

            // layout the image will have before the render pass begins (undefined, as we clear it)
            #ifdef VK_STRICT_INITIAL_LAYOUT
            if (output.m_isPresent)
                colorAttachment.initialLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
            else
                colorAttachment.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            #else
            if (output.m_loadOp == RenderPassSetup::LoadOp_Load)
                colorAttachment.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            else
                colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            #endif

            // layout to automatically transition to when the render pass finishes (present, as we'll present it to swap chain afterwards)
            if (output.m_isPresent)
            {
                colorAttachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
            }
            else if (output.m_transitionToWrite)
            {
                // assumption is 'next operation is write' is exceptional case
                colorAttachment.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            }
            else
            {
                // transition to read by default
                colorAttachment.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            }

            colorAttachments.push_back(colorAttachment);
            numNonDepthOutputs++;
        }
    }

    // input
    std::vector<VkAttachmentDescription> inputAttachments;
    for (const RenderPassSetup::Input& input : renderPassSetup.m_inputs)
    {
        if (input.m_canBindAsInput)
        {
            VkAttachmentDescription inputAttachment = {};
            VulkanTexture* deviceTexture = (VulkanTexture*)input.m_texture;

            // possibly we can get the attachment to build its own VkAttachmentDescription?
            inputAttachment.format = deviceTexture->GetVkFormat();
            inputAttachment.samples = VK_SAMPLE_COUNT_1_BIT; // no multisample
            inputAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
            inputAttachment.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            inputAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            inputAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;

            if (input.m_isDepthStencil)
            {
#ifdef HACK_DEPTH_STENCIL_GENERAL
                inputAttachment.initialLayout = inputAttachment.finalLayout = VK_IMAGE_LAYOUT_GENERAL;
#else
                inputAttachment.initialLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
                inputAttachment.finalLayout = input.m_transitionToWrite ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
#endif
            }
            else
            {
                inputAttachment.initialLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;//VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
                inputAttachment.finalLayout = input.m_transitionToWrite ? VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            }

            inputAttachments.push_back(inputAttachment);
        }
    }

    // create
    std::vector<VkAttachmentDescription> attachments;
    for (VkAttachmentDescription colorAttachment : colorAttachments)
    {
        attachments.push_back(colorAttachment);
        transitions.push_back(SetupToPass::Transition(colorAttachment.initialLayout, colorAttachment.finalLayout));
    }
    for (VkAttachmentDescription inputAttachment : inputAttachments)
    {
        attachments.push_back(inputAttachment);
        transitions.push_back(SetupToPass::Transition(inputAttachment.initialLayout, inputAttachment.finalLayout));
    }
    assert(transitions.size() == attachments.size());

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
    newSetupToPass.m_crc32 = new_crc32;
    newSetupToPass.m_transitions = transitions;
    newSetupToPass.m_numNonDepthOutputs = numNonDepthOutputs;
    newSetupToPass.m_vkRenderPass = vkRenderPass;
    s_setupToPass.push_back(newSetupToPass);
#endif

    return &s_setupToPass.back();
}
