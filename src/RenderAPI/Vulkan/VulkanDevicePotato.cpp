#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Derived/VulkanPotato.h"
#include "RenderAPI/Vulkan/Derived/VulkanRenderPass.h"

Potato* Device::CreatePotato(const ResourceName& debugName, const bool isMain)
{
    return new VulkanPotato(debugName, isMain);
}

void Device::AddPostProcess(Potato* potato, PostProcess* postProcess)
{
    VulkanPotato* devicePotato = (VulkanPotato*)potato;

    devicePotato->AddPostProcess(postProcess);
}

/* nuking for now, may never return TODO:
void Device::AttachRenderPass(RenderPass* renderPass, const bool isFinal, RenderPass* inputPass)
{
    VulkanRenderPass* deviceRenderPass = (VulkanRenderPass*)renderPass;
    VulkanRenderPass* deviceInputPass = (VulkanRenderPass*)inputPass;

    deviceRenderPass->Attach(&gVulkan.m_logicalDevice, gVulkan.m_swapChain, gVulkan.m_swapChain.GetExtent(), isFinal, inputPass, nullptr);
}

void Device::DetachRenderPass(RenderPass* renderPass)
{
    VulkanRenderPass* deviceRenderPass = (VulkanRenderPass*)renderPass;

    deviceRenderPass->Detach(&gVulkan.m_logicalDevice);
}*/

void Device::BeginPotato(Potato* potato)
{
    VulkanPotato* devicePotato = (VulkanPotato*)potato;
    devicePotato->Begin();
}

void Device::EndPotato(Potato* potato)
{
    VulkanPotato* devicePotato = (VulkanPotato*)potato;
    devicePotato->PostProcessAndEnd();
}