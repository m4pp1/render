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
    static RenderPass* CreateRenderPass(const ResourceName& debugName, enum BakedRenderPass bakedRenderPass, const Device::RenderTargetFormat renderTargetFormat, RenderPass* inputPass);

    VulkanRenderPass(const ResourceName& debugName, BakedRenderPass bakedRenderPass, VulkanRenderPass* inputPass)
        : m_bakedRenderPass(bakedRenderPass)
        , m_name(debugName.m_text)
        , m_inputPass(inputPass)
        , m_attached(false)
    {
        s_allRenderPass.push_back(this);
    }

    ~VulkanRenderPass()
    {
        assertm(!m_attached, "call ManualDestructor() from your derived destructor. we can't call Detach() here as the derived class has already been destructed");

        std::vector<VulkanRenderPass*>::iterator iter = std::find(s_allRenderPass.begin(), s_allRenderPass.end(), this);
        assert(iter != s_allRenderPass.end());
        s_allRenderPass.erase(iter);
    }

    static void StaticAttach(LogicalDevice* logicalDevice, const SwapChain& swapChain)
    {
        memset(s_vkBakedRenderPass, 0, sizeof(s_vkBakedRenderPass));

        for (VulkanRenderPass* renderPass : s_allRenderPass)
            renderPass->Attach(logicalDevice, swapChain);

        s_attached = true;
    }

    static void StaticDetach(LogicalDevice* logicalDevice)
    {
        for (VulkanRenderPass* renderPass : s_allRenderPass)
            renderPass->Detach(logicalDevice);

        for (size_t i = 0; i < num_BakedRenderPass; ++i)
            if (s_vkBakedRenderPass[i])
                vkDestroyRenderPass(logicalDevice->GetDevice(), s_vkBakedRenderPass[i], nullptr);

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

    VkRenderPass GetVkRenderPass() const { return m_vkRenderPass; }
    virtual bool FillTextures(std::vector<Texture*>& textures) const { return false; }

private:
    void Attach(LogicalDevice* logicalDevice, const SwapChain& swapChain)
    {
        const VkExtent2D& extent = swapChain.GetExtent();

        m_frameData.resize(swapChain.GetNum());
        m_vkFormat = swapChain.GetFormat(); // TODO: not very flexible, we should be able to decide this in derived classes

        VirtualAttach(logicalDevice, swapChain, m_frameData);

        bool needsDepthStencil;
        m_vkRenderPass = StaticCreateBakedRenderPass(logicalDevice, m_bakedRenderPass, swapChain, m_inputPass, &needsDepthStencil);

        if (needsDepthStencil)
            m_depthStencil = (VulkanTexture*)gVulkan.g_device->CreateDepthBuffer(ResourceName("DS"), extent.width, extent.height);
        else
            m_depthStencil = nullptr;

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
            framebufferInfo.width = extent.width;
            framebufferInfo.height = extent.height;
            framebufferInfo.layers = 1;

            VK_CHECK(vkCreateFramebuffer(logicalDevice->GetDevice(), &framebufferInfo, nullptr, &frameData.m_vkFrameBuffer));
            swapIndex++;
        }

        m_attached = true;
    }

    void Detach(LogicalDevice* logicalDevice)
    {
        VirtualDetach(logicalDevice, m_frameData);

        for (FrameData& frameData : m_frameData)
            vkDestroyFramebuffer(gVulkan.GetVkDevice(), frameData.m_vkFrameBuffer, nullptr);

        delete m_depthStencil;

        m_attached = false;
    }

    static VkRenderPass StaticCreateBakedRenderPass(LogicalDevice* logicalDevice, BakedRenderPass bakedRenderPass, const SwapChain& swapChain, VulkanRenderPass* inputPass, bool* needsDepthStencil)
    {
        assert(bakedRenderPass < num_BakedRenderPass);

        switch (bakedRenderPass)
        {
        case BakedRenderPass_SingleDefaultAndResolve:
        case BakedRenderPass_Default:
            *needsDepthStencil = true;
            break;
        case BakedRenderPass_Resolve:
            *needsDepthStencil = false;
            break;
        default:
            assert(false);
        }

        if (!s_vkBakedRenderPass[bakedRenderPass])
        {
            VkImageLayout imageLayout;
            switch (bakedRenderPass)
            {
            case BakedRenderPass_SingleDefaultAndResolve:
            case BakedRenderPass_Resolve:
                // layout to automatically transition to when the render pass finishes (present, as we'll present it to swap chain afterwards)
                imageLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
                break;
            case BakedRenderPass_Default:
                imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
                break;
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
            if (*needsDepthStencil)
            {
                depthAttachmentRef.attachment = nextAttachmentIndex++;
                depthAttachmentRef.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
                subpass.pDepthStencilAttachment = &depthAttachmentRef;
            }

            VkAttachmentReference inputAttachmentRef = {};
            if (inputPass)
            {
                inputAttachmentRef.attachment = nextAttachmentIndex++;
                inputAttachmentRef.layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                subpass.pInputAttachments = &inputAttachmentRef;
                subpass.inputAttachmentCount = inputPass ? 1 : 0;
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
            if (inputPass)
            {
                // possibly we can get the attachment to build its own VkAttachmentDescription?
                inputAttachment.format = inputPass->m_vkFormat;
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
            if (*needsDepthStencil)
                attachments.push_back(depthAttachment);
            if (inputPass)
                attachments.push_back(inputAttachment);

            VkRenderPassCreateInfo renderPassInfo = {};
            renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
            renderPassInfo.attachmentCount = (uint32_t)attachments.size();
            renderPassInfo.pAttachments = attachments.data();
            renderPassInfo.subpassCount = 1;
            renderPassInfo.pSubpasses = &subpass;
            renderPassInfo.dependencyCount = 1;
            renderPassInfo.pDependencies = &dependency;

            VkResult result = vkCreateRenderPass(logicalDevice->GetDevice(), &renderPassInfo, nullptr, &s_vkBakedRenderPass[bakedRenderPass]);
            assert(result == VK_SUCCESS);
        }

        return s_vkBakedRenderPass[bakedRenderPass];
    }

protected:
    void ManualDestructor()
    {
        if (m_attached)
            Detach(&gVulkan.m_logicalDevice);
    }

protected:
    // semi-persistent static data
    static VkRenderPass s_vkBakedRenderPass[num_BakedRenderPass];
    static std::vector<VulkanRenderPass*> s_allRenderPass;
    static bool s_attached;

    // persistent data
    BakedRenderPass         m_bakedRenderPass;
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

    virtual void VirtualAttach(LogicalDevice* logicalDevice, const SwapChain& swapChain, std::vector<FrameData>& frameData) = 0;
    virtual void VirtualDetach(LogicalDevice* logicalDevice, std::vector<FrameData>& frameData)=0;
};

// final pass: pulls VkImage[]s from SwapChain
class VulkanFinalRenderPass : public VulkanRenderPass
{
public:
    VulkanFinalRenderPass(const ResourceName& debugName, BakedRenderPass bakedRenderPass, VulkanRenderPass* inputPass)
        : VulkanRenderPass(debugName, bakedRenderPass, inputPass)
    {
    }

    ~VulkanFinalRenderPass()
    {
        ManualDestructor();
    }

protected:
    void VirtualAttach(LogicalDevice* logicalDevice, const SwapChain& swapChain, std::vector<FrameData>& frameData)
    {
        const std::vector<VkImage>& swapChainImages = swapChain.GetSwapChainImages();

        for (int i = 0; i < frameData.size(); ++i)
        {
            frameData[i].m_vkImage = swapChainImages[i];
            frameData[i].m_imageView.Init(logicalDevice->GetDevice(), frameData[i].m_vkImage, VK_IMAGE_VIEW_TYPE_2D, swapChain.GetFormat(), VK_IMAGE_ASPECT_COLOR_BIT, 1 /* 2 for stero */);
        }
    }

    void VirtualDetach(LogicalDevice* logicalDevice, std::vector<FrameData>& frameData)
    {
        for (FrameData& frameData : m_frameData)
        {
            frameData.m_imageView.Done(logicalDevice->GetDevice());
        }
    }

private:
    VkRenderPass m_finalPass;
    bool m_needsDepthStencil;
};

// supplemental passes compatible with the main pass
// note: since the pipeline specifies the render pass, if you wish to use any pipelines usually used on the main render pass
// then you must use a compatible render targets (ie. your render targets must be the same format as the swap chain)
class VulkanOtherRenderPass : public VulkanRenderPass
{
public:
    VulkanOtherRenderPass(const ResourceName& debugName, BakedRenderPass bakedRenderPass, VulkanRenderPass* inputPass)
        : VulkanRenderPass(debugName, bakedRenderPass, inputPass)
    {
    }

    ~VulkanOtherRenderPass()
    {
        ManualDestructor();
    }

    bool FillTextures(std::vector<Texture*>& textures) const
    {
        textures.clear();

        for (VulkanTexture* texture : m_textures)
            textures.push_back(texture);

        return true;
    }

protected:
    void VirtualAttach(LogicalDevice* logicalDevice, const SwapChain& swapChain, std::vector<FrameData>& frameData)
    {
        m_textures.reserve(frameData.size());
        m_textures.clear();

        int i = 0;
        for (FrameData& frameData : m_frameData)
        {
            char rtName[100];
            sprintf_s(rtName, "%s RT %d", m_name.c_str(), (int)i++);
            VulkanTexture* texture = (VulkanTexture*)gVulkan.g_device->CreateRenderTarget(
                ResourceName(rtName), 
                swapChain.GetExtent().width, 
                swapChain.GetExtent().height, 
                Device::RenderTargetFormat_BackBufferCompatible);
            m_textures.push_back(texture);

            frameData.m_vkImage = texture->m_image.vkImage;
            frameData.m_imageView = texture->m_imageView;
        }
    }

    void VirtualDetach(LogicalDevice* logicalDevice, std::vector<FrameData>& frameData)
    {
        for (FrameData& frameData : m_frameData)
        {
        }

        for (VulkanTexture* texture : m_textures)
        {
            delete texture;
        }
    }

    std::vector<VulkanTexture*> m_textures;
};

inline RenderPass* VulkanRenderPass::CreateRenderPass(const ResourceName& debugName, enum BakedRenderPass bakedRenderPass, const Device::RenderTargetFormat renderTargetFormat, RenderPass* inputPass)
{
    VulkanRenderPass* renderPass = nullptr;

    switch (bakedRenderPass)
    {
    case BakedRenderPass_SingleDefaultAndResolve:
        renderPass = new VulkanFinalRenderPass(debugName, bakedRenderPass, (VulkanRenderPass*)inputPass);
        break;

    case BakedRenderPass_Default:
        renderPass = new VulkanOtherRenderPass(debugName, bakedRenderPass, (VulkanRenderPass*)inputPass);
        break;

    case BakedRenderPass_Resolve:
        renderPass = new VulkanFinalRenderPass(debugName, bakedRenderPass, (VulkanRenderPass*)inputPass);
        break;
    }

    assert(renderPass);

    // if we missed attach, Attach() us now
    if (s_attached)
        renderPass->Attach(&gVulkan.m_logicalDevice, gVulkan.m_swapChain);

    return renderPass;
}
