#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanRenderPass.h"
#include "RenderAPI/Vulkan/Derived/VulkanTexture.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/SwapChain.h"
#include "RenderAPI/Vulkan/Abstractions/DeferredDestroy.h"
#include "RenderAPI/Device.h"
#include "System/Log.h"
#include "System/crc32.h"

#define REUSE_RENDER_PASS // fixme: crash on shutdown when disabled

//#define DEBUG_LOG_RENDER_PASS

//#define DEBUG_EXPLICIT_MANUAL_TRANSITIONS_AFTER_RENDERPASS_TRANSITIONS

std::vector<VulkanRenderPass::SetupToPass> VulkanRenderPass::s_setupToPass;

void VulkanRenderPass::SetupToPass::Dump(const RenderPassSetup& setup) const
{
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
                #if VK_HEADER_VERSION > 126 // 1.1.130.0 is the next lunarg release to contain these
                HANDLE(DEPTH_ATTACHMENT_OPTIMAL_KHR)
                HANDLE(DEPTH_READ_ONLY_OPTIMAL_KHR)
                HANDLE(STENCIL_ATTACHMENT_OPTIMAL_KHR)
                HANDLE(STENCIL_READ_ONLY_OPTIMAL_KHR)
                #endif
            }
            #undef HANDLE
            assert(false);
            return nullptr;
        }

        static char* FormatAccess(const Texture* texture, const TextureViewData& viewData, const VkImageLayout vkLayout)
        {
            static char need[(TextureViewData::MaxMips + 1) * TextureViewData::MaxLayers + 1];

            uint32_t baseMip, numMips, baseLayer, numLayers;
            viewData.ParseToRange(texture, baseMip, numMips, baseLayer, numLayers);

            char* out = need;
            for (uint32_t a = 0; a < texture->GetNumLayers(); ++a)
            {
                for (uint32_t m = 0; m < texture->GetNumMips(); ++m)
                {
                    if (a < baseLayer || a >= baseLayer + numLayers ||
                        m < baseMip   || m >= baseMip   + numMips)
                    {
                        *out++ = ' ';
                    }
                    else
                    {
                        switch (vkLayout)
                        {
                        case VK_IMAGE_LAYOUT_UNDEFINED:
                            *out++ = '-';
                            break;
                        case VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL:
                        case VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL:
                            *out++ = 'W';
                            break;
                        case VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:
                        case VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL:
                            *out++ = 'R';
                            break;
                        case VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_STENCIL_ATTACHMENT_OPTIMAL:
                            *out++ = 'M';
                            break;
                        case VK_IMAGE_LAYOUT_PRESENT_SRC_KHR:
                            *out++ = 'P';
                            break;
                        default:
                            assert(0);
                            break;
                        }
                    }
                }

                if (a != baseLayer + numLayers - 1)
                    *out++ = '/';
            }
            *out++ = 0;

            return need;
        }

        static void Describe(const char* type, const RenderPassSetup::Base& base, const SetupToPass::Transition* transition)
        {
            const char* from = transition ? LayoutToName(transition->m_from) : "CANNOT_BIND";
            const char* to   = transition ? LayoutToName(transition->m_to)   : "CANNOT_BIND";

            Log("- [%s] %20s ", type, base.m_name.c_str());
            Log("(%-20s) -> ", FormatAccess(base.m_texture, base.m_viewData, transition->m_from));
            Log("(%-20s) -> ", FormatAccess(base.m_texture, base.m_viewData, VulkanTexture::StaticTextureLayoutToVkLayout(base.m_needLayout, base.IsDepthStencil())));
            Log("(%-20s)\n",   FormatAccess(base.m_texture, base.m_viewData, transition->m_to));
        }
    };

    Log("%s\n", setup.m_name.c_str());
    int i = 0;

    // nb. dump order of output, input is not ideal - but that's the order we built transitions in
    for (const RenderPassSetup::Output& output : setup.m_outputs)
    {
        Help::Describe("OUTPUT", output, &m_transitions[i]);

        i++;
    }
    for (const RenderPassSetup::Input& input : setup.m_inputs)
    {
        Help::Describe(input.m_canBindAsInput ? "INPUT " : "INPUTx", input, &m_transitions[i]);

        i++;
    }
    #endif
}

class VulkanRenderPassSetupHasher : public RenderPassSetupHasher
{
public:
    void Hash(Texture* texture)
    {
        VulkanTexture* deviceTexture = (VulkanTexture*)texture;
        m_crc.Add(deviceTexture->GetDeviceRenderTargetFormat());
        m_crc.Add(deviceTexture->GetType() == Texture::DepthBuffer); // depth textures require different layouts, so aren't compatible
    }

    void HashBytes(const void* bytes, size_t num)
    {
        m_crc.Add(bytes, num);
    }

    uint32_t Get() const
    {
        return m_crc.Get();
    }

private:
    RollingCRC m_crc;
};

VulkanRenderPass::VulkanRenderPass(
    const RenderPassSetup& renderPassSetup,
    const SwapChain& swapChain)
    : m_renderPassSetup(renderPassSetup) // it would be preferable to store a pointer to the one in s_setupToPass to avoid duplication, but vector<> usage complicates this
    , m_name(renderPassSetup.m_name)
{
    if (m_name == "debug")
        m_name = m_name;

    VulkanRenderPassSetupHasher hasher;
    renderPassSetup.Hash(hasher);
    m_compatHash = hasher.Get();

    const SetupToPass* setupToPass = FindOrCreateRenderPass(renderPassSetup, swapChain);
    m_vkRenderPass = setupToPass->m_vkRenderPass;
    m_numNonDepthOutputs = setupToPass->m_numNonDepthOutputs;

    Texture* firstTexture = renderPassSetup.m_outputs[0].m_texture;
    VkExtent2D extent = { firstTexture->GetWidth(), firstTexture->GetHeight() };

    const RenderPassSetup::Output& firstOutput = renderPassSetup.m_outputs[0];
#ifdef USE_BUFFER_PER_SWAP_INDEX
    m_vkFramebuffers.resize(swapChain.GetNum());

    for (size_t swapIndex = 0; swapIndex < swapChain.GetNum(); ++swapIndex)
#else
    VulkanTexture* firstDeviceTexture = (VulkanTexture*)renderPassSetup.m_outputs[0].m_texture;
    size_t numImages = firstDeviceTexture->GetNumImages();
    assert(numImages == 1 || firstOutput.m_isPresent || firstDeviceTexture->IsDynamic());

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
            VulkanTexture* deviceTexture = (VulkanTexture*)output.m_texture;
            size_t refSwapIndex = deviceTexture->TranslateSwapIndex(swapIndex);

            attachments.push_back(deviceTexture->GetRTV(output.m_viewData, refSwapIndex));
            m_debugImageRefs.push_back(deviceTexture->GetImage(refSwapIndex).m_vkImage);

            if (buildTransitions)
                m_textureTransitions.push_back(TextureTransition(setupToPass->m_transitions[transitionIndex++], output.m_texture, output.m_viewData));
        }

        for (const RenderPassSetup::Input& input : renderPassSetup.m_inputs)
        {
            if (input.m_canBindAsInput)
            {
                VulkanTexture* deviceTexture = (VulkanTexture*)input.m_texture;
                size_t refSwapIndex = deviceTexture->TranslateSwapIndex(swapIndex);

                // if we're reading from a depth stencil texture, we have to make sure we transition both depth and stencil aspects
                // so use W instead of R, as it has both set
                if (input.IsDepthStencil())
                    attachments.push_back(deviceTexture->GetRTV(input.m_viewData, refSwapIndex));
                else
                    attachments.push_back(deviceTexture->GetSRV(input.m_viewData, refSwapIndex));

                m_debugImageRefs.push_back(deviceTexture->GetImage(refSwapIndex).m_vkImage);
            }
            
            if (buildTransitions)
                m_textureTransitions.push_back(TextureTransition(setupToPass->m_transitions[transitionIndex++], input.m_texture, input.m_viewData));
        }

        if (buildTransitions)
            assert(m_textureTransitions.size() == setupToPass->m_transitions.size());

        VkFramebufferCreateInfo framebufferInfo = {};
        framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        framebufferInfo.renderPass = m_vkRenderPass;
        framebufferInfo.attachmentCount = (uint32_t)attachments.size();
        framebufferInfo.pAttachments = attachments.data();
        framebufferInfo.width  = extent.width  >> firstOutput.m_viewData.m_mipIndex;
        framebufferInfo.height = extent.height >> firstOutput.m_viewData.m_mipIndex;
        framebufferInfo.layers = 1;

        VK_CHECK(vkCreateFramebuffer(gVulkan.GetVkDevice(), &framebufferInfo, nullptr, &m_vkFramebuffers[swapIndex]));
    }

    for (const RenderPassSetup::Output output : renderPassSetup.m_outputs)
    {
        VkClearValue clearValue;

        if (output.IsDepthStencil())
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

    if (m_name == "debug")
        m_name = m_name;

    #ifdef VULKAN_DUMP_PER_FRAME_IMAGE_REFERENCES
    Log("VulkanRenderPass::Begin %08x, refs: ");
    for (VkImage vkImage : m_debugImageRefs)
        Log("%x ", vkImage);
    Log("\n");
    #endif

    size_t transitionIndex = 0; // for some reason debugger often won't show 'tex'
    for (const TextureTransition& transition : m_textureTransitions)
    {
        VulkanTexture* tex = (VulkanTexture*)transition.m_texture;
        Image& image = const_cast<Image&>(tex->GetCurrentSwapImage());

        #if defined(VK_STRICT_INITIAL_LAYOUT) || defined(VK_ALL_TEXTURES_START_UNDEFINED)
        uint32_t baseMip, numMips, baseLayer, numLayers;
        transition.m_viewData.ParseToRange(
            image.m_mipLevels, image.m_numLayers,
            baseMip, numMips, baseLayer, numLayers);

        if (m_renderPassSetup.m_fakePass)
            ; // USE_FAKE_RENDER_PASSES: this is getting increasingly awful, but ignore the check and assume we're already in attachment_optimal
        else
        {
            if (transition.m_from != transition.m_need)
            {
                // this should be a fairly exceptional case, first use this frame for a texture which would normally be written before being read
                assert(transition.m_isFirstInputUse);

                if (transition.m_isAuto)
                {
                    image.CheckImageLayout(baseMip, numMips, baseLayer, numLayers, transition.m_from);//assert(image.m_imageLayout == transition.m_from);
                    image.SetImageLayout(baseMip, numMips, baseLayer, numLayers, transition.m_need);
                }
                else
                {
                    bool isDepthStencil = (tex->GetType() == Texture::DepthBuffer);
                    VkImageAspectFlagBits vkAspect = isDepthStencil ? VkImageAspectFlagBits(VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT) : VK_IMAGE_ASPECT_COLOR_BIT;
                    image.TransitionImageLayout(commandBuffer->Get(),
                        baseMip, numMips, baseLayer, numLayers,
                        image.m_format,
                        transition.m_from,
                        transition.m_need,
                        vkAspect);
                }
            }
            else
            {
                image.CheckImageLayout(baseMip, numMips, baseLayer, numLayers, transition.m_from);//assert(image.m_imageLayout == transition.m_from);
            }
        }
        #else
        assert(transition.m_from == VK_IMAGE_LAYOUT_UNDEFINED || image.m_imageLayout == transition.m_from);
        #endif

        transitionIndex++;
    }

    if (m_renderPassSetup.m_fakePass == false)
    {
        RenderPassSetup::Output firstOutput = m_renderPassSetup.m_outputs[0];

        VkRenderPassBeginInfo renderPassInfo = {};
        renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        renderPassInfo.renderPass = m_vkRenderPass;
#ifdef USE_BUFFER_PER_SWAP_INDEX
        renderPassInfo.framebuffer = m_vkFramebuffers[swapIndex];
#else
        assert(m_vkFramebuffers.size() == 1 || firstOutput.m_isPresent || firstOutput.m_texture->IsDynamic());
        if (!firstOutput.m_isPresent && !firstOutput.m_texture->IsDynamic())
            swapIndex = 0;
        renderPassInfo.framebuffer = m_vkFramebuffers[swapIndex];
#endif

        // TODO: 
        // - there will be complications here if we actually want to set a 'global viewport' (eg. something from View)
        //   as we need to scale that viewport (likely in device coordinates) down to an equivalently reduced viewport here 
        //   (for our, potentially downscaled, texture).
        // - that would mean any subequent viewport/scissor modification needs to be in terms of that reduced area.
        Texture* firstTexture = firstOutput.m_texture;
        renderPassInfo.renderArea.offset = { 0, 0 };
        renderPassInfo.renderArea.extent.width  = firstTexture->GetWidth()  >> firstOutput.m_viewData.m_mipIndex;
        renderPassInfo.renderArea.extent.height = firstTexture->GetHeight() >> firstOutput.m_viewData.m_mipIndex;

        renderPassInfo.clearValueCount = (uint32_t)m_clearValues.size();
        renderPassInfo.pClearValues = m_clearValues.data(); // values for VK_ATTACHMENT_LOAD_OP_CLEAR

        // >> workaround for UNASSIGNED-BestPractices-vkCmdBeginRenderPass-ClearValueWithoutLoadOpClear
        bool anyLoadOpClear = false;
        for (const RenderPassSetup::Output& output : m_renderPassSetup.m_outputs)
            if (output.m_loadOp == VK_ATTACHMENT_LOAD_OP_CLEAR)
                anyLoadOpClear = true;
        if (!anyLoadOpClear)
            renderPassInfo.clearValueCount = 0;
        // <<

        commandBuffer->BeginPass(renderPassInfo);

        commandBuffer->SetViewport(renderPassInfo.renderArea.offset.x, renderPassInfo.renderArea.offset.y, renderPassInfo.renderArea.extent.width, renderPassInfo.renderArea.extent.height);
        commandBuffer->SetScissor( renderPassInfo.renderArea.offset.x, renderPassInfo.renderArea.offset.y, renderPassInfo.renderArea.extent.width, renderPassInfo.renderArea.extent.height);

        // currently just for scissor rect in lighting code
        gVulkan.m_currPassViewport = renderPassInfo.renderArea;
    }
}

void VulkanRenderPass::End(CommandBuffer* commandBuffer)
{
    if (m_renderPassSetup.m_fakePass == false)
        commandBuffer->EndPass();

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
                image.m_numLayers, image.m_mipLevels, image.m_format,
                transition.m_to, transition.m_to,
                vkAspect);
        }
        else
        {
            // portions from Device::TransitionTextureLayout()
            const bool isDepthStencil = (tex->GetType() == Texture::DepthBuffer);
            VkImageAspectFlagBits vkAspect = isDepthStencil ? VkImageAspectFlagBits(VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT) : VK_IMAGE_ASPECT_COLOR_BIT;

            image.TransitionImageLayout(commandBuffer->Get(),
                image.m_numLayers, image.m_mipLevels, image.m_format,
                transition.m_from, transition.m_to,
                vkAspect);
        }
#else
        if (transition.m_need == transition.m_to)
            continue;

        uint32_t baseMip, numMips, baseLayer, numLayers;
        transition.m_viewData.ParseToRange(
            image.m_mipLevels, image.m_numLayers,
            baseMip, numMips, baseLayer, numLayers);

        if (transition.m_isAuto && !m_renderPassSetup.m_fakePass) // TODO: kinda a hack, if we're a fake pass, it's just simpler to transition it
        {
            const_cast<Image&>(image).SetImageLayout(
                baseMip, numMips, baseLayer, numLayers, 
                transition.m_to);
        }
        else
        {
            // portions from Device::TransitionTextureLayout()
            const bool isDepthStencil = (tex->GetType() == Texture::DepthBuffer);
            VkImageAspectFlagBits vkAspect = isDepthStencil ? VkImageAspectFlagBits(VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT) : VK_IMAGE_ASPECT_COLOR_BIT;

            const_cast<Image&>(image).TransitionImageLayout(
                commandBuffer->Get(),
                baseMip, numMips, baseLayer, numLayers, 
                image.m_format,
                transition.m_need, transition.m_to,
                vkAspect);
        }
#endif
    }

    gVulkan.MarkerEnd();
}

const VulkanRenderPass::SetupToPass* VulkanRenderPass::FindOrCreateRenderPass(const RenderPassSetup& renderPassSetup, const SwapChain& swapChain) const
{
    VulkanRenderPassSetupHasher hasher;
    renderPassSetup.Hash(hasher);
    uint32_t new_crc32 = hasher.Get();

    //if (renderPassSetup.m_name == "upscale to native")
    //    printf("plap\n");

#ifdef REUSE_RENDER_PASS
    // already exists?
    for (const SetupToPass& old : s_setupToPass)
        if (old.m_crc32 == new_crc32)
        {
            #ifdef DEBUG_LOG_RENDER_PASS
            Log("old VkRenderPass %x (reusing for %s): ", old.m_vkRenderPass, renderPassSetup.m_name.c_str());
            old.Dump(renderPassSetup);
            #endif

            return &old;
        }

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

        if (output.IsDepthStencil())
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
            inputAttachmentRef.layout = VulkanTexture::StaticTextureLayoutToVkLayout(input.m_needLayout, input.IsDepthStencil());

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
        if (output.IsDepthStencil())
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

            depthAttachment.initialLayout = VulkanTexture::StaticTextureLayoutToVkLayout(depthStencil->m_needLayout, true, depthStencil->m_isFirstUse);
            depthAttachment.finalLayout   = VulkanTexture::StaticTextureLayoutToVkLayout(depthStencil->m_nextLayout, true);

            colorAttachments.push_back(depthAttachment);
        }
        else
        {
            VkAttachmentDescription colorAttachment = {};
            VulkanTexture* deviceTexture = (VulkanTexture*)output.m_texture;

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
                #ifdef VK_STRICT_INITIAL_LAYOUT
                colorAttachment.initialLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
                #else
                colorAttachment.initialLayout = output.m_isFirstUse ? VK_IMAGE_LAYOUT_UNDEFINED : VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
                #endif
                colorAttachment.finalLayout   = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
            }
            else
            {
                colorAttachment.initialLayout = VulkanTexture::StaticTextureLayoutToVkLayout(output.m_needLayout, false, output.m_isFirstUse);
                colorAttachment.finalLayout   = VulkanTexture::StaticTextureLayoutToVkLayout(output.m_nextLayout, false);
            }

            colorAttachments.push_back(colorAttachment);
            numNonDepthOutputs++;
        }
    }

    // input
    struct AttachmentAndFlag
    {
        VkAttachmentDescription attachment;
        VkImageLayout needLayout;
        bool canBind;
        bool isFirstUse;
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

        //if (deviceTexture->GetName() == "mainShadowDepth")
        //    deviceTexture = deviceTexture;
        if (input.m_isFirstUse)
        {
            // reasonable 'first use this frame' layout
            // used render targets are transitioned back to 'write' at the end of the frame by PassChain::Attach_SetNextLayoutsFromNeedLayouts()
            bool isTarget =
                deviceTexture->GetType() == Texture::RenderTarget ||
                deviceTexture->GetType() == Texture::DepthBuffer;
            TextureLayout firstUseLayout = isTarget ? TextureLayout_Write : TextureLayout_Read;

            inputAttachment.initialLayout = VulkanTexture::StaticTextureLayoutToVkLayout(firstUseLayout, input.IsDepthStencil());
        }
        else
            inputAttachment.initialLayout = VulkanTexture::StaticTextureLayoutToVkLayout(input.m_needLayout, input.IsDepthStencil());
        inputAttachment.finalLayout   = VulkanTexture::StaticTextureLayoutToVkLayout(input.m_nextLayout, input.IsDepthStencil());

        AttachmentAndFlag aaf;
        aaf.attachment = inputAttachment;
        aaf.needLayout = VulkanTexture::StaticTextureLayoutToVkLayout(input.m_needLayout, input.IsDepthStencil()); // generally this will be initialLayout
        aaf.canBind = input.m_canBindAsInput;
        aaf.isFirstUse = input.m_isFirstUse;
        inputAttachments.push_back(aaf);
    }

    // create
    std::vector<VkAttachmentDescription> attachments;
    for (VkAttachmentDescription colorAttachment : colorAttachments)
    {
        attachments.push_back(colorAttachment);
        transitions.push_back(SetupToPass::Transition(colorAttachment.initialLayout, colorAttachment.initialLayout, colorAttachment.finalLayout, true, true, false));
    }
    for (const AttachmentAndFlag& inputAttachment : inputAttachments)
    {
        if (inputAttachment.canBind)
            attachments.push_back(inputAttachment.attachment);
        transitions.push_back(SetupToPass::Transition(
            inputAttachment.attachment.initialLayout, inputAttachment.needLayout, inputAttachment.attachment.finalLayout, false, 
            inputAttachment.canBind, inputAttachment.isFirstUse));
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
    //assert(vkRenderPass != (VkRenderPass)0xf74ed1000000029e);

#ifdef REUSE_RENDER_PASS
    // shared: name is unlikely to be helpful
#else
    VulkanDebug::SetObjectName(VK_OBJECT_TYPE_RENDER_PASS, (uint64_t)vkRenderPass, renderPassSetup.m_name.c_str());
#endif

//#ifdef REUSE_RENDER_PASS << removed ifdef, we still have to add them or we have nothing to return
    SetupToPass newSetupToPass;
    newSetupToPass.m_setup = renderPassSetup;
    newSetupToPass.m_crc32 = new_crc32;
    newSetupToPass.m_transitions = transitions;
    newSetupToPass.m_numNonDepthOutputs = numNonDepthOutputs;
    newSetupToPass.m_vkRenderPass = vkRenderPass;
    s_setupToPass.push_back(newSetupToPass);

    #ifdef DEBUG_LOG_RENDER_PASS
    Log("new VkRenderPass %x: ", vkRenderPass);
    newSetupToPass.Dump(renderPassSetup);
    #endif
//#endif

    return &s_setupToPass.back();
}
