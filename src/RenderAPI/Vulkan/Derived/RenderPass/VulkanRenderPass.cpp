#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/RenderPass/VulkanRenderPass.h"
#include "RenderAPI/Vulkan/Derived/RenderPass/VulkanFinalRenderPass.h"
#include "RenderAPI/Vulkan/Derived/RenderPass/VulkanOtherRenderPass.h"
#include "RenderAPI/Vulkan/Derived/VulkanTexture.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/SwapChain.h"
#include "RenderAPI/Device.h"

std::vector<VulkanRenderPass::SetupToPass>  VulkanRenderPass::s_setupToPass;
std::vector<VulkanRenderPass*>              VulkanRenderPass::s_allRenderPass;
bool                                        VulkanRenderPass::s_attached;

RenderPass* VulkanRenderPass::CreateRenderPass(const ResourceName& debugName, const RenderPassSetup& renderPassSetup)
{
    SwapChain& swapChain = gVulkan.m_swapChain;
    VkExtent2D extent = swapChain.GetExtent(); // TODO: allow override this

    std::vector<SwapIndexTextureSet> swapIndexTextureSets;
    Texture* depthStencilTexture = nullptr;

    if (renderPassSetup.m_depthStencil)
        depthStencilTexture = new VulkanTexture("DS", extent.width, extent.height, Texture::DepthBuffer);//(VulkanTexture*)gVulkan.g_device->CreateDepthBuffer(ResourceName("DS"), extent.width, extent.height);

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

    // not sure about this
    if (s_attached)
        renderPass->Attach(&gVulkan.m_logicalDevice, swapChain);

    return renderPass;
}

VulkanRenderPass::VulkanRenderPass(
    const std::vector<SwapIndexTextureSet>& swapIndexTextures, Texture* depthStencilTexture,
    const SwapChain& swapChain,
    const ResourceName& debugName,
    const RenderPassSetup& renderPassSetup)
    : RenderPass(swapIndexTextures, depthStencilTexture)
    , m_vkRenderPass(FindOrCreateRenderPass(renderPassSetup, swapChain))
    , m_name(debugName.m_text)
    , m_inputPass((VulkanRenderPass*)renderPassSetup.m_inputPass)
    , m_vkFormat(swapChain.GetFormat()) // TODO: implement custom formats
    , m_depthStencil((VulkanTexture*)depthStencilTexture)
    , m_attached(false)
    , m_targetsSwapChain(false)
{
    m_swapIndexData.resize(swapChain.GetNum());
    s_allRenderPass.push_back(this);
}

VulkanRenderPass::~VulkanRenderPass()
{
    if (m_attached)
        Detach(&gVulkan.m_logicalDevice);

    std::vector<VulkanRenderPass*>::iterator iter = std::find(s_allRenderPass.begin(), s_allRenderPass.end(), this);
    assert(iter != s_allRenderPass.end());
    s_allRenderPass.erase(iter);
}

void VulkanRenderPass::StaticAttach(LogicalDevice* logicalDevice, const SwapChain& swapChain)
{
    for (VulkanRenderPass* renderPass : s_allRenderPass)
        renderPass->Attach(logicalDevice, swapChain);

    s_attached = true;
}

void VulkanRenderPass::StaticDetach(LogicalDevice* logicalDevice)
{
    for (VulkanRenderPass* renderPass : s_allRenderPass)
        renderPass->Detach(logicalDevice);

    s_attached = false;
}

void VulkanRenderPass::StaticDestroyVkRenderPasses()
{
    for (SetupToPass& setupToPass : s_setupToPass)
        vkDestroyRenderPass(gVulkan.GetVkDevice(), setupToPass.m_vkRenderPass, nullptr);

    s_setupToPass.clear();
}

void VulkanRenderPass::Begin(uint32_t swapIndex, const VkExtent2D& extent, CommandBuffer* commandBuffer)
{
    gVulkan.MarkerBegin(m_name.c_str());

    VkRenderPassBeginInfo renderPassInfo = {};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassInfo.renderPass = m_vkRenderPass;
    renderPassInfo.framebuffer = m_swapIndexData[swapIndex].m_vkFrameBuffer;

    renderPassInfo.renderArea.offset = { 0, 0 };
    renderPassInfo.renderArea.extent = extent;

    std::array<VkClearValue, 2> clearValues = {};
    clearValues[0].color = { Device::s_clearColour[0], Device::s_clearColour[1], Device::s_clearColour[2], Device::s_clearColour[3] };
    clearValues[1].depthStencil = { 1.0f, 0 };

    renderPassInfo.clearValueCount = (uint32_t)(m_depthStencil ? clearValues.size() : 1);
    renderPassInfo.pClearValues = clearValues.data(); // values for VK_ATTACHMENT_LOAD_OP_CLEAR

    commandBuffer->BeginPass(renderPassInfo);
}

void VulkanRenderPass::End(CommandBuffer* commandBuffer)
{
    commandBuffer->EndPass();

    gVulkan.MarkerEnd();
}

void VulkanRenderPass::EnsureTextureAttached(VulkanTexture* texture, const SwapChain& swapChain)
{
    if (texture->m_image.vkImage)
    {
        // on first attach, we have the valid texture setup during normal construction
        // so we don't need to do anything here
    }
    else
    {
        // however, if we've been detached, we'll have had our render target destroyed
        // so we need to recreate one here, *but* without changing the Texture pointer
        gVulkan.RecreateTexture(texture, swapChain.GetExtent().width, swapChain.GetExtent().height);
    }
}

void VulkanRenderPass::Attach(LogicalDevice* logicalDevice, const SwapChain& swapChain)
{
    m_swapIndexData.resize(swapChain.GetNum());

#if 0
    if (m_depthStencil)
        EnsureTextureAttached(m_depthStencil, swapChain);

    VirtualAttach(logicalDevice, swapChain);
#else
    AttachTextures(logicalDevice, swapChain);
    for (int is = 0; is < m_swapIndexTextureSets.size(); ++is)
    {
        SwapIndexTextureSet& t = m_swapIndexTextureSets[is];

        m_swapIndexData[is].m_targetData.resize(t.m_targetTextures.size());

        for (int it = 0; it < t.m_targetTextures.size(); ++it)
        {
            VulkanTexture* deviceTexture = (VulkanTexture*)t.m_targetTextures[it];

            m_swapIndexData[is].m_targetData[it].m_vkImage = deviceTexture->m_image.vkImage;
            m_swapIndexData[is].m_targetData[it].m_imageView = deviceTexture->m_imageView;
        }
    }
#endif

    int swapIndex = 0;
    for (SwapIndexData& swapIndexData : m_swapIndexData)
    {
        std::vector<VkImageView> attachments;

        for (TargetData& target : swapIndexData.m_targetData)
            attachments.push_back(target.m_imageView.vkImageView);

        if (m_depthStencil)
            attachments.push_back(m_depthStencil->GetVkImageView());

        if (m_inputPass)
            for (TargetData& input : m_inputPass->m_swapIndexData[swapIndex].m_targetData)
                attachments.push_back(input.m_imageView.vkImageView);

        VkFramebufferCreateInfo framebufferInfo = {};
        framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        framebufferInfo.renderPass = m_vkRenderPass;
        framebufferInfo.attachmentCount = (uint32_t)attachments.size();
        framebufferInfo.pAttachments = attachments.data();
        framebufferInfo.width = swapChain.GetExtent().width;
        framebufferInfo.height = swapChain.GetExtent().height;
        framebufferInfo.layers = 1;

        VK_CHECK(vkCreateFramebuffer(logicalDevice->GetDevice(), &framebufferInfo, nullptr, &swapIndexData.m_vkFrameBuffer));
        swapIndex++;
    }

    m_attached = true;
}

void VulkanRenderPass::Detach(LogicalDevice* logicalDevice)
{
#if 1
    DetachTextures(logicalDevice);
    for (int is = 0; is < m_swapIndexTextureSets.size(); ++is)
    {
        SwapIndexTextureSet& t = m_swapIndexTextureSets[is];

        for (int it = 0; it < t.m_targetTextures.size(); ++it)
        {
            m_swapIndexData[is].m_targetData[it].m_vkImage = nullptr;
            m_swapIndexData[is].m_targetData[it].m_imageView.vkImageView = nullptr;
        }
    }
#endif

    for (SwapIndexData& swapIndexData : m_swapIndexData)
        vkDestroyFramebuffer(gVulkan.GetVkDevice(), swapIndexData.m_vkFrameBuffer, nullptr);

#if 0
    if (m_depthStencil)
        m_depthStencil->InternalClear(&gVulkan.m_logicalDevice, true);
#endif

    m_attached = false;
}

void VulkanRenderPass::AttachTextures(LogicalDevice* logicalDevice, const SwapChain& swapChain)
{
    unsigned int width = swapChain.GetExtent().width;
    unsigned int height = swapChain.GetExtent().height;

    if (m_depthStencil)
    {
        m_depthStencil->CreateDepthBuffer(width, height);
    }

    if (m_targetsSwapChain)
    {
        const std::vector<VkImage>& swapChainImages = swapChain.GetSwapChainImages();

        for (int swapIndex = 0; swapIndex < m_swapIndexData.size(); ++swapIndex)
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
            //SwapIndexData& swapIndexData = m_swapIndexData[swapIndex];

            //swapIndexData.m_targetData.resize(swapIndexTextures.m_targetTextures.size());

            for (int targetIndex = 0; targetIndex < swapIndexTextures.m_targetTextures.size(); ++targetIndex)
            {
                VulkanTexture* targetTexture = (VulkanTexture*)(swapIndexTextures.m_targetTextures[targetIndex]);
                //TargetData& targetData = swapIndexData.m_targetData[targetIndex];

                targetTexture->CreateRenderTarget(width, height, DeviceRenderTargetFormat::DeviceRenderTargetFormat_BackBufferCompatible);
            }
        }
    }
}

// destroy the internal resources but keep the Texture, as things are referring to it
void VulkanRenderPass::DetachTextures(LogicalDevice* logicalDevice)
{
    for (int swapIndex = 0; swapIndex < m_swapIndexData.size(); ++swapIndex)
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

VkRenderPass VulkanRenderPass::FindOrCreateRenderPass(const RenderPassSetup& renderPassSetup, const SwapChain& swapChain)
{
    // already exists?
    for (const SetupToPass& old : s_setupToPass)
        if (old.m_setup.Matches(renderPassSetup))
            return old.m_vkRenderPass;

    // no, so create it
    VulkanRenderPass* deviceRenderPass = (VulkanRenderPass*)renderPassSetup.m_inputPass;

    VkImageLayout imageLayout;
    if (renderPassSetup.m_finalPass)
    {
        // layout to automatically transition to when the render pass finishes (present, as we'll present it to swap chain afterwards)
        imageLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    }
    else
    {
        imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    }

    // sub-passes
    // "subsequent rendering operations that depend on the contents of framebuffers in previous passes, for example a sequence of post-processing effects that are applied one after another.
    //  If you group these rendering operations into one render pass, then Vulkan is able to reorder the operations and conserve memory bandwidth for possibly better performance. 
    //  For our very first triangle, however, we'll stick to a single subpass."
    // sub-passes allow us to reuse the buffer and offer better performance than separate passes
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

    VkAttachmentReference inputAttachmentRef = {};
    if (renderPassSetup.m_inputPass)
    {
        inputAttachmentRef.attachment = nextAttachmentIndex++;
        inputAttachmentRef.layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        subpass.pInputAttachments = &inputAttachmentRef;
        subpass.inputAttachmentCount = 1;
    }

    // subpass dependencies (ie. dependencies between subpasses)
    VkSubpassDependency dependency = {};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL; // dependency index (or magic value indicating implicit subpass before/after the render pass)
    dependency.dstSubpass = 0; // first sub-pass

    dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT; // wait for swap chain to finish reading image
    dependency.srcAccessMask = 0;

    dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT; // operations which should wait on this. prevent transition happening until necessary
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    // render pass
    VkAttachmentDescription colorAttachment = {};
    colorAttachment.format = swapChain.GetFormat();
    colorAttachment.samples = VK_SAMPLE_COUNT_1_BIT; // no multisample

    // colour and depth
    colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; // clear values on load (can likely avoid on some passes)
    colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE; // ?

    // TODO: stencil
    colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;

    colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED; // layout the image will have before the render pass begins (undefined, as we clear it)
    colorAttachment.finalLayout = imageLayout;

    VkAttachmentDescription inputAttachment = {};
    if (renderPassSetup.m_inputPass)
    {
        // possibly we can get the attachment to build its own VkAttachmentDescription?
        inputAttachment.format = deviceRenderPass->m_vkFormat;
        inputAttachment.samples = VK_SAMPLE_COUNT_1_BIT; // no multisample
        inputAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
        inputAttachment.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        inputAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        inputAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        inputAttachment.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        inputAttachment.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    }

    VkAttachmentDescription depthAttachment = {};
    depthAttachment.format = Image::sDepthFormat;
    depthAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
    depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    depthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;			// reckless
    depthAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;	// reckless
    depthAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;	// reckless
    depthAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    depthAttachment.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    std::vector<VkAttachmentDescription> attachments;
    attachments.push_back(colorAttachment);
    if (renderPassSetup.m_depthStencil)
        attachments.push_back(depthAttachment);
    if (renderPassSetup.m_inputPass)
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

    SetupToPass newSetupToPass;
    newSetupToPass.m_setup = renderPassSetup;
    newSetupToPass.m_vkRenderPass = vkRenderPass;
    s_setupToPass.push_back(newSetupToPass);

    return vkRenderPass;
}