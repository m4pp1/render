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
    VulkanRenderPass()
    {
    }

    void Attach(LogicalDevice* logicalDevice, VkRenderPass mainRenderPass, const VkExtent2D& extent, size_t numSwapImage)
    {
        m_frameData.resize(numSwapImage);

        // default to supplied vkRenderPass
        bool needsDepthStencil = true;
        m_vkRenderPass = mainRenderPass;
        m_ownsRenderPass = false;

        VirtualAttach(logicalDevice, mainRenderPass, extent, m_frameData, m_vkRenderPass, m_ownsRenderPass, needsDepthStencil);

        if (needsDepthStencil)
            m_depthStencil = (VulkanTexture*)gVulkan.g_device->CreateDepthBuffer(ResourceName("DS"), extent.width, extent.height);
        else
            m_depthStencil = nullptr;

        for(FrameData& frameData : m_frameData)
        {
            std::vector<VkImageView> attachments;
            attachments.push_back(frameData.m_imageView.vkImageView);

            if (needsDepthStencil)
                attachments.push_back(m_depthStencil->GetVkImageView());

            VkFramebufferCreateInfo framebufferInfo = {};
            framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
            framebufferInfo.renderPass = m_vkRenderPass;
            framebufferInfo.attachmentCount = (uint32_t)attachments.size();
            framebufferInfo.pAttachments = attachments.data();
            framebufferInfo.width =  extent.width;
            framebufferInfo.height = extent.height;
            framebufferInfo.layers = 1;

            VK_CHECK(vkCreateFramebuffer(logicalDevice->GetDevice(), &framebufferInfo, nullptr, &frameData.m_vkFrameBuffer));
        }
    }

    void Detach(LogicalDevice* logicalDevice)
    {
        VirtualDetach(logicalDevice, m_frameData);

        for (FrameData& frameData : m_frameData)
        {
            //delete frameData.m_renderTarget;
            vkDestroyFramebuffer(gVulkan.GetVkDevice(), frameData.m_vkFrameBuffer, nullptr);
        }

        if (m_ownsRenderPass)
            vkDestroyRenderPass(logicalDevice->GetDevice(), m_vkRenderPass, nullptr);

        delete m_depthStencil;
    }

    VkFramebuffer GetFrameBuffer(size_t swapImage) { return m_frameData[swapImage].m_vkFrameBuffer; }

protected:
    struct FrameData
    {
        VkImage             m_vkImage;
        ImageView           m_imageView;
        VkFramebuffer       m_vkFrameBuffer;
    };

    std::vector<FrameData>  m_frameData;
    VulkanTexture*			m_depthStencil;
    VkRenderPass            m_vkRenderPass;
    bool                    m_ownsRenderPass;

    virtual void VirtualAttach(LogicalDevice* logicalDevice, VkRenderPass mainRenderPass, const VkExtent2D& extent, std::vector<FrameData>& frameData, VkRenderPass& vkRenderPass, bool& ownsRenderPass, bool& needsDepthStencil) = 0;
    virtual void VirtualDetach(LogicalDevice* logicalDevice, std::vector<FrameData>& frameData)=0;
};

// final pass: pulls VkImage[]s from SwapChain
class VulkanFinalRenderPass : public VulkanRenderPass
{
public:
    VulkanFinalRenderPass(SwapChain& swapChain, bool needsDepthStencil)
        : m_swapChain(swapChain)
        , m_needsDepthStencil(needsDepthStencil)
    {
    }

    void HackSetFinalPass(VkRenderPass finalPass)
    {
        m_finalPass = finalPass;
    }

protected:
    void VirtualAttach(LogicalDevice* logicalDevice, VkRenderPass mainRenderPass, const VkExtent2D& extent, std::vector<FrameData>& frameData, VkRenderPass& vkRenderPass, bool& ownsRenderPass, bool& needsDepthStencil)
    {
        std::vector<VkImage>& swapChainImages = m_swapChain.GetSwapChainImages();

        needsDepthStencil = m_needsDepthStencil;

        for (int i = 0; i < frameData.size(); ++i)
        {
            frameData[i].m_vkImage = swapChainImages[i];
            frameData[i].m_imageView.Init(logicalDevice->GetDevice(), frameData[i].m_vkImage, VK_IMAGE_VIEW_TYPE_2D, m_swapChain.GetFormat(), VK_IMAGE_ASPECT_COLOR_BIT, 1 /* 2 for stero */);
        }

        vkRenderPass = /*mainRenderPass*/m_finalPass;
        ownsRenderPass = false;
    }

    void VirtualDetach(LogicalDevice* logicalDevice, std::vector<FrameData>& frameData)
    {
        for (FrameData& frameData : m_frameData)
        {
            frameData.m_imageView.Done(logicalDevice->GetDevice());
        }
    }

private:
    SwapChain& m_swapChain;
    VkRenderPass m_finalPass;
    bool m_needsDepthStencil;
};

// supplemental passes compatible with the main pass
// note: since the pipeline specifies the render pass, if you wish to use any pipelines usually used on the main render pass
// then you must use a compatible render targets (ie. your render targets must be the same format as the swap chain)
class VulkanExtraRenderPass : public VulkanRenderPass
{
public:
    VulkanExtraRenderPass(const std::string& passName)
        : VulkanRenderPass()
        , m_name(passName)
    {
    }

protected:
    void VirtualAttach(LogicalDevice* logicalDevice, VkRenderPass mainRenderPass, const VkExtent2D& extent, std::vector<FrameData>& frameData, VkRenderPass& vkRenderPass, bool& ownsRenderPass, bool& needsDepthStencil)
    {
        m_textures.resize(frameData.size());

        int i = 0;
        for (FrameData& frameData : m_frameData)
        {
            char rtName[100];
            sprintf_s(rtName, "%s RT %d", m_name.c_str(), (int)i++);
            VulkanTexture* texture = (VulkanTexture*)gVulkan.g_device->CreateRenderTarget(
                ResourceName(rtName), 
                extent.width, extent.height, 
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
    std::string m_name;
};
