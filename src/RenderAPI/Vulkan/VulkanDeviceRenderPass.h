// RenderPass holds: the VkRenderPass, a DepthStencil texture, ImageView[]s

#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Pass/RenderPass.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/SwapChain.h"
#include "RenderAPI/Vulkan/VulkanDeviceTexture.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Device.h"

// base class
class VulkanRenderPass : public RenderPass
{
public:
    static RenderPass* CreateRenderPass(const ResourceName& debugName, const RenderPassSetup& renderPassSetup);

    VulkanRenderPass(
        const std::vector<TargetTexture>& targetTextures, Texture* depthStencilTexture,
        const SwapChain& swapChain,
        const ResourceName& debugName, 
        const RenderPassSetup& renderPassSetup)
        : RenderPass(targetTextures, depthStencilTexture)
        , m_vkRenderPass(FindOrCreateRenderPass(renderPassSetup, swapChain))
        , m_name(debugName.m_text)
        , m_inputPass((VulkanRenderPass*)renderPassSetup.m_inputPass)
        , m_vkFormat(swapChain.GetFormat()) // TODO: implement custom formats
        , m_depthStencil((VulkanTexture*)depthStencilTexture)
        , m_attached(false)
    {
        m_frameData.resize(swapChain.GetNum());
        s_allRenderPass.push_back(this);
    }

    ~VulkanRenderPass()
    {
        assert(!m_attached); // probably you need to Detach() in your virtual dtor (you can't do it here, as your derived class is already destroyed)

        std::vector<VulkanRenderPass*>::iterator iter = std::find(s_allRenderPass.begin(), s_allRenderPass.end(), this);
        assert(iter != s_allRenderPass.end());
        s_allRenderPass.erase(iter);

        delete m_depthStencil;
    }

    static void StaticAttach(LogicalDevice* logicalDevice, const SwapChain& swapChain)
    {
        for (VulkanRenderPass* renderPass : s_allRenderPass)
            renderPass->Attach(logicalDevice, swapChain);

        s_attached = true;
    }

    static void StaticDetach(LogicalDevice* logicalDevice)
    {
        for (VulkanRenderPass* renderPass : s_allRenderPass)
            renderPass->Detach(logicalDevice);

        s_attached = false;
    }

    void Begin(uint32_t swapIndex, const VkExtent2D& extent, CommandBuffer* commandBuffer)
    {
        gVulkan.MarkerBegin(m_name.c_str());

        VkRenderPassBeginInfo renderPassInfo = {};
        renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        renderPassInfo.renderPass = m_vkRenderPass;
        renderPassInfo.framebuffer = m_frameData[swapIndex].m_vkFrameBuffer;

        renderPassInfo.renderArea.offset = { 0, 0 };
        renderPassInfo.renderArea.extent = extent;

        std::array<VkClearValue, 2> clearValues = {};
        clearValues[0].color = { Device::s_clearColour[0], Device::s_clearColour[1], Device::s_clearColour[2], Device::s_clearColour[3] };
        clearValues[1].depthStencil = { 1.0f, 0 };

        renderPassInfo.clearValueCount = (uint32_t)(m_depthStencil ? clearValues.size() : 1);
        renderPassInfo.pClearValues = clearValues.data(); // values for VK_ATTACHMENT_LOAD_OP_CLEAR

        commandBuffer->BeginPass(renderPassInfo);
    }

    void End(CommandBuffer* commandBuffer)
    {
        commandBuffer->EndPass();

        gVulkan.MarkerEnd();
    }

    static void DestroyVkRenderPasses()
    {
        for (SetupToPass& setupToPass : s_setupToPass)
            vkDestroyRenderPass(gVulkan.GetVkDevice(), setupToPass.m_vkRenderPass, nullptr);
        
        s_setupToPass.clear();
    }

    VkRenderPass GetVkRenderPass() const { return m_vkRenderPass; }
    virtual bool FillTextures(std::vector<Texture*>& textures) const { return false; }

protected:
    void Attach(LogicalDevice* logicalDevice, const SwapChain& swapChain)
    {
        m_frameData.resize(swapChain.GetNum());

        if (m_depthStencil)
        {
            // TODO: bit of a clunky dupe of VulkanOtherRenderPass::VirtualAttach()
            if (m_depthStencil->m_image.vkImage)
            {
            }
            else
            {
                uint32_t newWidth = swapChain.GetExtent().width;
                uint32_t newHeight = swapChain.GetExtent().height;

                VulkanTexture* dummyTexture = (VulkanTexture*)gVulkan.g_device->CreateDepthBuffer(
                    ResourceName("FIXME"), // TODO:
                    newWidth, newHeight);

                m_depthStencil->InternalResize(newWidth, newHeight);
                m_depthStencil->m_image = dummyTexture->m_image;
                m_depthStencil->m_imageView = dummyTexture->m_imageView;

                dummyTexture->InternalClear(&gVulkan.m_logicalDevice, false);
                delete dummyTexture;
            }
        }

        VirtualAttach(logicalDevice, swapChain);

        int swapIndex = 0;
        for (FrameData& frameData : m_frameData)
        {
            std::vector<VkImageView> attachments;
            attachments.push_back(frameData.m_imageView.vkImageView);

            if (m_depthStencil)
                attachments.push_back(m_depthStencil->GetVkImageView());

            if (m_inputPass)
                attachments.push_back(m_inputPass->m_frameData[swapIndex].m_imageView.vkImageView);

            VkFramebufferCreateInfo framebufferInfo = {};
            framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
            framebufferInfo.renderPass = m_vkRenderPass;
            framebufferInfo.attachmentCount = (uint32_t)attachments.size();
            framebufferInfo.pAttachments = attachments.data();
            framebufferInfo.width = swapChain.GetExtent().width;
            framebufferInfo.height = swapChain.GetExtent().height;
            framebufferInfo.layers = 1;

            VK_CHECK(vkCreateFramebuffer(logicalDevice->GetDevice(), &framebufferInfo, nullptr, &frameData.m_vkFrameBuffer));
            swapIndex++;
        }

        m_attached = true;
    }

    void Detach(LogicalDevice* logicalDevice)
    {
        VirtualDetach(logicalDevice);

        for (FrameData& frameData : m_frameData)
            vkDestroyFramebuffer(gVulkan.GetVkDevice(), frameData.m_vkFrameBuffer, nullptr);

        if (m_depthStencil)
            m_depthStencil->InternalClear(&gVulkan.m_logicalDevice, true);

        m_attached = false;
    }

    virtual void VirtualAttach(LogicalDevice* logicalDevice, const SwapChain& swapChain) = 0;
    virtual void VirtualDetach(LogicalDevice* logicalDevice) = 0;

private:
    struct SetupToPass
    {
        RenderPassSetup     m_setup;
        VkRenderPass        m_vkRenderPass;
    };

    VkRenderPass FindOrCreateRenderPass(const RenderPassSetup& renderPassSetup, const SwapChain& swapChain)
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

protected:
    // semi-persistent static data
    static std::vector<VulkanRenderPass*> s_allRenderPass;
    static std::vector<SetupToPass> s_setupToPass;
    static bool s_attached;

    // persistent data
    std::string             m_name;
    VulkanRenderPass*       m_inputPass;
    bool                    m_attached;

    // transient data
    struct FrameData
    {
        VkImage             m_vkImage;
        ImageView           m_imageView;
        VkFramebuffer       m_vkFrameBuffer;
    };

    VkRenderPass            m_vkRenderPass;
    std::vector<FrameData>  m_frameData;
    VulkanTexture*			m_depthStencil;
    VkFormat                m_vkFormat;
};

// final pass: pulls VkImage[]s from SwapChain
class VulkanFinalRenderPass : public VulkanRenderPass
{
public:
    VulkanFinalRenderPass(const std::vector<TargetTexture>& targetTextures, Texture* depthStencilTexture, const SwapChain& swapChain, const ResourceName& debugName, const RenderPassSetup& renderPassSetup)
        : VulkanRenderPass(targetTextures, depthStencilTexture, swapChain, debugName, renderPassSetup)
    {
        assert(targetTextures.size() == 0);
    }

    ~VulkanFinalRenderPass()
    {
    }

protected:
    void VirtualAttach(LogicalDevice* logicalDevice, const SwapChain& swapChain)
    {
        const std::vector<VkImage>& swapChainImages = swapChain.GetSwapChainImages();

        for (int i = 0; i < m_frameData.size(); ++i)
        {
            m_frameData[i].m_vkImage = swapChainImages[i];
            m_frameData[i].m_imageView.Init(logicalDevice->GetDevice(), m_frameData[i].m_vkImage, VK_IMAGE_VIEW_TYPE_2D, swapChain.GetFormat(), VK_IMAGE_ASPECT_COLOR_BIT, 1);
        }
    }

    void VirtualDetach(LogicalDevice* logicalDevice)
    {
        for (FrameData& frameData : m_frameData)
        {
            frameData.m_imageView.Done(logicalDevice->GetDevice());
        }
    }
};

// supplemental passes compatible with the main pass
// note: since the pipeline specifies the render pass, if you wish to use any pipelines usually used on the main render pass
// then you must use a compatible render targets (ie. your render targets must be the same format as the swap chain)
class VulkanOtherRenderPass : public VulkanRenderPass
{
public:
    VulkanOtherRenderPass(const std::vector<TargetTexture>& targetTextures, Texture* depthStencilTexture, SwapChain& swapChain, const ResourceName& debugName, const RenderPassSetup& renderPassSetup)
        : VulkanRenderPass(targetTextures, depthStencilTexture, swapChain, debugName, renderPassSetup)
    {
    }

    // TODO: something needs to actually delete the textures in the base class too
    ~VulkanOtherRenderPass()
    {
        if (m_attached)
            Detach(&gVulkan.m_logicalDevice);
    }

protected:
    void VirtualAttach(LogicalDevice* logicalDevice, const SwapChain& swapChain)
    {
        for (TargetTexture& targetTexture : m_targetTextures)
        {
            // TODO: this doesn't work with multiple TargetTextures, as m_frameData[] only supports one texture
            for (int swapIndex = 0; swapIndex < swapChain.GetNum(); ++swapIndex)
            {
                VulkanTexture* texture = (VulkanTexture*)(targetTexture.m_swapTexture[swapIndex]);

                if (texture->m_image.vkImage)
                {
                    // on first attach, we have the valid texture setup during normal construction
                    // so we don't need to do anything here
                }
                else
                {
                    // however, if we've been detached, we'll have had our render target destroyed
                    // so we need to recreate one here, *but* without changing the Texture pointer
                    uint32_t newWidth = swapChain.GetExtent().width;
                    uint32_t newHeight = swapChain.GetExtent().height;

                    VulkanTexture* dummyTexture = (VulkanTexture*)gVulkan.g_device->CreateRenderTarget(
                        ResourceName("FIXME"), // TODO:
                        newWidth, newHeight,
                        Device::RenderTargetFormat_BackBufferCompatible); // TODO
                    
                    texture->InternalResize(newWidth, newHeight);
                    texture->m_image = dummyTexture->m_image;
                    texture->m_imageView = dummyTexture->m_imageView;

                    dummyTexture->InternalClear(&gVulkan.m_logicalDevice, false);
                    delete dummyTexture;
                }

                m_frameData[swapIndex].m_vkImage = texture->m_image.vkImage;
                m_frameData[swapIndex].m_imageView = texture->m_imageView;
            }
        }
    }

    // this is fiddly, we need to keep the Texture pointers, but remove their guts :O
    void VirtualDetach(LogicalDevice* logicalDevice)
    {
        for (TargetTexture& targetTexture : m_targetTextures)
        {
            // TODO: this doesn't work with multiple TargetTextures, as m_frameData[] only supports one texture
            for (int swapIndex = 0; swapIndex < targetTexture.m_swapTexture.size(); ++swapIndex)
            {
                VulkanTexture* texture = (VulkanTexture*)(targetTexture.m_swapTexture[swapIndex]);

                // destroy the internal resources
                // but keep the Texture, as things are referring to it
                texture->InternalClear(&gVulkan.m_logicalDevice, true);
            }
        }
    }

    // implemented in derived class to avoid accidental use on swapchain
    bool FillTextures(std::vector<Texture*>& textures) const
    {
        textures.reserve(m_frameData.size());
        assert(m_targetTextures.size() == 1); // caller is only expecting 1 atm

        for (const TargetTexture& target : m_targetTextures)
            for (Texture* texture : target.m_swapTexture)
                textures.push_back(texture);

        return true;
    }
};

inline RenderPass* VulkanRenderPass::CreateRenderPass(const ResourceName& debugName, const RenderPassSetup& renderPassSetup)
{
    VulkanRenderPass* renderPass = nullptr;
    std::vector<TargetTexture> targetTextures;
    Texture* depthStencilTexture = nullptr;
    SwapChain& swapChain = gVulkan.m_swapChain;
    VkExtent2D extent = swapChain.GetExtent(); // TODO: allow override this

    if (renderPassSetup.m_depthStencil)
        depthStencilTexture = (VulkanTexture*)gVulkan.g_device->CreateDepthBuffer(ResourceName("DS"), extent.width, extent.height);

    if (renderPassSetup.m_finalPass)
    {
        renderPass = new VulkanFinalRenderPass(targetTextures, depthStencilTexture, swapChain, debugName, renderPassSetup);
    }
    else
    {
        std::vector<TargetTexture> targetTextures;
        for (int target = 0; target < renderPassSetup.m_numTarget; ++target)
        {
            TargetTexture targetTexture;
            for (int swapIndex = 0; swapIndex < swapChain.GetNum(); ++swapIndex)
            {
                char rtName[100];
                sprintf_s(rtName, "%s RT %d", debugName.m_text.c_str(), swapIndex);
                VulkanTexture* texture = (VulkanTexture*)gVulkan.g_device->CreateRenderTarget(
                    ResourceName(rtName),
                    extent.width,
                    extent.height,
                    Device::RenderTargetFormat_BackBufferCompatible);
                targetTexture.m_swapTexture.push_back(texture);
            }
            targetTextures.push_back(targetTexture);
        }

        renderPass = new VulkanOtherRenderPass(targetTextures, depthStencilTexture, swapChain, debugName, renderPassSetup);
    }

    if (s_attached)
        renderPass->Attach(&gVulkan.m_logicalDevice, swapChain);

    return renderPass;
}
