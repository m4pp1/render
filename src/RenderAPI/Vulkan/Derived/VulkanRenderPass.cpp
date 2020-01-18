#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanRenderPass.h"
#include "RenderAPI/Vulkan/Derived/VulkanTexture.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/SwapChain.h"
#include "RenderAPI/Vulkan/Abstractions/DeferredDestroy.h"
#include "RenderAPI/Device.h"
#include "System/Log.h"

//#define REUSE_RENDER_PASS // fixme: crash on shutdown when disabled

#define DEBUG_LOG_RENDER_PASS

//#define DEBUG_EXPLICIT_MANUAL_TRANSITIONS_AFTER_RENDERPASS_TRANSITIONS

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

    Texture* firstTexture = renderPassSetup.m_outputs[0].m_renderTarget;
    VkExtent2D extent = { firstTexture->GetWidth(), firstTexture->GetHeight() };

#ifdef USE_BUFFER_PER_SWAP_INDEX
    m_vkFramebuffers.resize(swapChain.GetNum());

    for (size_t swapIndex = 0; swapIndex < swapChain.GetNum(); ++swapIndex)
#else
    const RenderPassSetup::Output& firstOutput = renderPassSetup.m_outputs[0];
    VulkanTexture* firstDeviceTexture = (VulkanTexture*)renderPassSetup.m_outputs[0].m_renderTarget;
    size_t numImages = firstDeviceTexture->GetNumImages();
    assert(numImages == 1 || firstOutput.m_isPresent);

    m_vkFramebuffers.resize(numImages);
    for (size_t swapIndex = 0; swapIndex < numImages; ++swapIndex)
#endif
    {
        // attachment order should match that in CreateRenderPass
        std::vector<VkImageView> attachments;
        size_t transitionIndex = 0;
        bool buildTransitions = (swapIndex == 0); // we only want to do this once

        for (const RenderPassSetup::Output output : renderPassSetup.m_outputs)
        {
            VulkanTexture* deviceTexture = (VulkanTexture*)output.m_renderTarget;
            size_t refSwapIndex = deviceTexture->TranslateSwapIndex(swapIndex);

            attachments.push_back(deviceTexture->GetWVkImageView(refSwapIndex));

            if (buildTransitions)
                m_textureTransitions.push_back(TextureTransition(setupToPass->m_transitions[transitionIndex++], output.m_renderTarget));
        }

        for (const RenderPassSetup::Input& input : renderPassSetup.m_inputs)
        {
            if (input.m_canBindAsInput)
            {
                VulkanTexture* deviceTexture = (VulkanTexture*)input.m_texture;
                size_t refSwapIndex = deviceTexture->TranslateSwapIndex(swapIndex);

                // if we're reading from a depth stencil texture, we have to make sure we transition both depth and stencil aspects
                // so use W instead of R, as it has both set
                if (input.m_isDepthStencil)
                    attachments.push_back(deviceTexture->GetWVkImageView(refSwapIndex));
                else
                    attachments.push_back(deviceTexture->GetRVkImageView(refSwapIndex));
            }
            
            if (buildTransitions)
                m_textureTransitions.push_back(TextureTransition(setupToPass->m_transitions[transitionIndex++], input.m_texture));
        }

        if (buildTransitions)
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
            clearValue.color = { output.m_clearColour.x, output.m_clearColour.y, output.m_clearColour.z, output.m_clearColour.w };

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

    if (m_name == "mainScene-tiles")
        m_name = m_name;

    for (const TextureTransition& transition : m_textureTransitions)
    {
        VulkanTexture* tex = (VulkanTexture*)transition.m_texture;
        const Image& image = tex->GetCurrentSwapImage();

        #ifdef DEBUG_FORCE_ALL_TRANSITIONS_MANUAL
        if (image.m_imageLayout != transition.m_from)
        {
            const bool isDepthStencil = (tex->GetType() == Texture::DepthBuffer);
            VkImageAspectFlagBits vkAspect = isDepthStencil ? VkImageAspectFlagBits(VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT) : VK_IMAGE_ASPECT_COLOR_BIT;

            image.TransitionImageLayout(commandBuffer->Get(),
                image.m_layers, image.m_mipLevels, image.m_format,
                image.m_imageLayout, transition.m_from,
                vkAspect);
        }
        #endif

        #ifdef VK_STRICT_INITIAL_LAYOUT
        assert(image.m_imageLayout == transition.m_from);
        #else
        assert(transition.m_from == VK_IMAGE_LAYOUT_UNDEFINED || image.m_imageLayout == transition.m_from);
        #endif
    }

    RenderPassSetup::Output firstOutput = m_renderPassSetup.m_outputs[0];

    VkRenderPassBeginInfo renderPassInfo = {};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassInfo.renderPass = m_vkRenderPass;
#ifdef USE_BUFFER_PER_SWAP_INDEX
    renderPassInfo.framebuffer = m_vkFramebuffers[swapIndex];
#else
    assert(m_vkFramebuffers.size() == 1 || firstOutput.m_isPresent);
    if (!firstOutput.m_isPresent)
        swapIndex = 0;
    renderPassInfo.framebuffer = m_vkFramebuffers[swapIndex];
#endif

    // TODO: 
    // - there will be complications here if we actually want to set a 'global viewport' (eg. something from View)
    //   as we need to scale that viewport (likely in device coordinates) down to an equivalently reduced viewport here 
    //   (for our, potentially downscaled, texture).
    // - that would mean any subequent viewport/scissor modification needs to be in terms of that reduced area.
    Texture* firstTexture = m_renderPassSetup.m_outputs[0].m_renderTarget;
    renderPassInfo.renderArea.offset = { 0, 0 };
    renderPassInfo.renderArea.extent.width  = firstTexture->GetWidth();
    renderPassInfo.renderArea.extent.height = firstTexture->GetHeight();

    renderPassInfo.clearValueCount = (uint32_t)m_clearValues.size();
    renderPassInfo.pClearValues = m_clearValues.data(); // values for VK_ATTACHMENT_LOAD_OP_CLEAR

    commandBuffer->BeginPass(renderPassInfo);

    commandBuffer->SetViewport(renderPassInfo.renderArea.offset.x, renderPassInfo.renderArea.offset.y, renderPassInfo.renderArea.extent.width, renderPassInfo.renderArea.extent.height);
    commandBuffer->SetScissor( renderPassInfo.renderArea.offset.x, renderPassInfo.renderArea.offset.y, renderPassInfo.renderArea.extent.width, renderPassInfo.renderArea.extent.height);

    // currently just for scissor rect in lighting code
    gVulkan.m_currPassViewport = renderPassInfo.renderArea;
}

void VulkanRenderPass::End(CommandBuffer* commandBuffer)
{
    commandBuffer->EndPass();

#ifdef DEBUG_FORCE_ALL_TRANSITIONS_MANUAL
#else
    for (const TextureTransition& transition : m_textureTransitions)
    {
        VulkanTexture* tex = (VulkanTexture*)transition.m_texture;
        const Image& image = tex->GetCurrentSwapImage();

#ifdef DEBUG_EXPLICIT_MANUAL_TRANSITIONS_AFTER_RENDERPASS_TRANSITIONS
        if (transition.m_isAuto)
        {
            image.m_imageLayout = transition.m_to;

            const bool isDepthStencil = (tex->GetType() == Texture::DepthBuffer);
            VkImageAspectFlagBits vkAspect = isDepthStencil ? VkImageAspectFlagBits(VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT) : VK_IMAGE_ASPECT_COLOR_BIT;

            image.TransitionImageLayout(commandBuffer->Get(),
                image.m_layers, image.m_mipLevels, image.m_format,
                transition.m_to, transition.m_to,
                vkAspect);
        }
        else
        {
            // portions from Device::TransitionTextureLayout()
            const bool isDepthStencil = (tex->GetType() == Texture::DepthBuffer);
            VkImageAspectFlagBits vkAspect = isDepthStencil ? VkImageAspectFlagBits(VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT) : VK_IMAGE_ASPECT_COLOR_BIT;

            image.TransitionImageLayout(commandBuffer->Get(),
                image.m_layers, image.m_mipLevels, image.m_format,
                transition.m_from, transition.m_to,
                vkAspect);
        }
#else
        if (transition.m_from == transition.m_to)
            continue;

        if (transition.m_isAuto)
            image.m_imageLayout = transition.m_to;
        else
        {
            // portions from Device::TransitionTextureLayout()
            const bool isDepthStencil = (tex->GetType() == Texture::DepthBuffer);
            VkImageAspectFlagBits vkAspect = isDepthStencil ? VkImageAspectFlagBits(VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT) : VK_IMAGE_ASPECT_COLOR_BIT;

            image.TransitionImageLayout(commandBuffer->Get(), 
                image.m_layers, image.m_mipLevels, image.m_format,
                transition.m_from, transition.m_to,
                vkAspect);
        }
#endif
    }
#endif

    gVulkan.MarkerEnd();
}

void CRCTexture(RollingCRC& crc, Texture* texture)
{
    VulkanTexture* deviceTexture = (VulkanTexture*)texture;
    crc.Add(deviceTexture->GetDeviceRenderTargetFormat());
}

const VulkanRenderPass::SetupToPass* VulkanRenderPass::FindOrCreateRenderPass(const RenderPassSetup& renderPassSetup, const SwapChain& swapChain) const
{
    RollingCRC newRollingCRC;
    renderPassSetup.CRC(newRollingCRC);
    uint32_t new_crc32 = newRollingCRC.Get();

#ifdef REUSE_RENDER_PASS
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
            depthAttachmentRef.layout = VulkanTexture::StaticTextureLayoutToVkLayout(output.m_needLayout, true);
            subpass.pDepthStencilAttachment = &depthAttachmentRef;
            depthStencil = &output;
        }
        else
        {
            colorAttachmentRef.attachment = nextAttachmentIndex++;
            colorAttachmentRef.layout = VulkanTexture::StaticTextureLayoutToVkLayout(output.m_needLayout, false); // which layout to have during a subpass that uses this reference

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
            inputAttachmentRef.layout = VulkanTexture::StaticTextureLayoutToVkLayout(input.m_needLayout, input.m_isDepthStencil);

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

            depthAttachment.initialLayout = VulkanTexture::StaticTextureLayoutToVkLayout(depthStencil->m_needLayout, true);
            depthAttachment.finalLayout   = VulkanTexture::StaticTextureLayoutToVkLayout(depthStencil->m_nextLayout, true);

            #ifdef DEBUG_FORCE_ALL_TRANSITIONS_MANUAL
            depthAttachment.finalLayout = depthAttachment.initialLayout;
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

            if (output.m_isPresent)
            {
                colorAttachment.initialLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
                colorAttachment.finalLayout   = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
            }
            else
            {
                colorAttachment.initialLayout = VulkanTexture::StaticTextureLayoutToVkLayout(output.m_needLayout, false);
                colorAttachment.finalLayout   = VulkanTexture::StaticTextureLayoutToVkLayout(output.m_nextLayout, false);
            }

            #ifdef DEBUG_FORCE_ALL_TRANSITIONS_MANUAL
            colorAttachment.finalLayout = colorAttachment.initialLayout;
            #endif

            colorAttachments.push_back(colorAttachment);
            numNonDepthOutputs++;
        }
    }

    // input
    struct AttachmentAndFlag
    {
        VkAttachmentDescription attachment;
        bool canBind;
    };
    std::vector<AttachmentAndFlag> inputAttachments;
    for (const RenderPassSetup::Input& input : renderPassSetup.m_inputs)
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

        inputAttachment.initialLayout = VulkanTexture::StaticTextureLayoutToVkLayout(input.m_needLayout, input.m_isDepthStencil);
        inputAttachment.finalLayout   = VulkanTexture::StaticTextureLayoutToVkLayout(input.m_nextLayout, input.m_isDepthStencil);

        #ifdef DEBUG_FORCE_ALL_TRANSITIONS_MANUAL
        inputAttachment.finalLayout = inputAttachment.initialLayout;
        #endif

        AttachmentAndFlag aaf;
        aaf.attachment = inputAttachment;
        aaf.canBind = input.m_canBindAsInput;
        inputAttachments.push_back(aaf);
    }

    // create
    std::vector<VkAttachmentDescription> attachments;
    for (VkAttachmentDescription colorAttachment : colorAttachments)
    {
        attachments.push_back(colorAttachment);
        transitions.push_back(SetupToPass::Transition(colorAttachment.initialLayout, colorAttachment.finalLayout, true));
    }
    for (const AttachmentAndFlag& inputAttachment : inputAttachments)
    {
        if (inputAttachment.canBind)
            attachments.push_back(inputAttachment.attachment);
        transitions.push_back(SetupToPass::Transition(inputAttachment.attachment.initialLayout, inputAttachment.attachment.finalLayout, inputAttachment.canBind));
    }
    //assert(transitions.size() == attachments.size()); << TODO: fix me, doesn't work since inputs are added regardless of their canBind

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

#ifdef DEBUG_LOG_RENDER_PASS
    struct Help
    {
        static const char* LayoutToName(const VkImageLayout layout)
        {
            #define HANDLE(x) case VK_IMAGE_LAYOUT_##x: return #x;
            switch (layout)
            {
                HANDLE(UNDEFINED)
                HANDLE(GENERAL)
                HANDLE(COLOR_ATTACHMENT_OPTIMAL)
                HANDLE(DEPTH_STENCIL_ATTACHMENT_OPTIMAL)
                HANDLE(DEPTH_STENCIL_READ_ONLY_OPTIMAL)
                HANDLE(SHADER_READ_ONLY_OPTIMAL)
                HANDLE(TRANSFER_SRC_OPTIMAL)
                HANDLE(TRANSFER_DST_OPTIMAL)
                HANDLE(PREINITIALIZED)
                HANDLE(DEPTH_READ_ONLY_STENCIL_ATTACHMENT_OPTIMAL)
                HANDLE(DEPTH_ATTACHMENT_STENCIL_READ_ONLY_OPTIMAL)
                HANDLE(PRESENT_SRC_KHR)
                HANDLE(SHARED_PRESENT_KHR)
                HANDLE(SHADING_RATE_OPTIMAL_NV)
                HANDLE(FRAGMENT_DENSITY_MAP_OPTIMAL_EXT)
                HANDLE(DEPTH_ATTACHMENT_OPTIMAL_KHR)
                HANDLE(DEPTH_READ_ONLY_OPTIMAL_KHR)
                HANDLE(STENCIL_ATTACHMENT_OPTIMAL_KHR)
                HANDLE(STENCIL_READ_ONLY_OPTIMAL_KHR)
            }
            #undef HANDLE
            assert(false);
            return nullptr;
        }

        static void Describe(const char* type, const RenderPassSetup::Base& base, const SetupToPass::Transition* transition)
        {
            const char* from = transition ? LayoutToName(transition->m_from) : "CANNOT_BIND";
            const char* to   = transition ? LayoutToName(transition->m_to)   : "CANNOT_BIND";

            Log("- [%s] %20s need:%42s initial(%42s) -> final(%42s)\n", type, base.m_name.c_str(), 
                LayoutToName(VulkanTexture::StaticTextureLayoutToVkLayout(base.m_needLayout, base.m_isDepthStencil)),
                from, to);
        }
    };

    Log("%s\n", renderPassSetup.m_name.c_str());
    int i = 0;
    for (const RenderPassSetup::Output& output : renderPassSetup.m_outputs)
    {
        Help::Describe("OUTPUT", output, &transitions[i]);

        i++;
    }
    for (const RenderPassSetup::Input& input : renderPassSetup.m_inputs)
    {
        //if (input.m_canBindAsInput)
        {
            Help::Describe("INPUT ", input, &transitions[i]);
            i++;
        }
        //else
        //    Help::Describe("INPUT ", input, nullptr, nullptr);
    }
#endif

//#ifdef REUSE_RENDER_PASS
    SetupToPass newSetupToPass;
    newSetupToPass.m_setup = renderPassSetup;
    newSetupToPass.m_crc32 = new_crc32;
    newSetupToPass.m_transitions = transitions;
    newSetupToPass.m_numNonDepthOutputs = numNonDepthOutputs;
    newSetupToPass.m_vkRenderPass = vkRenderPass;
    s_setupToPass.push_back(newSetupToPass);
//#endif

    return &s_setupToPass.back();
}
