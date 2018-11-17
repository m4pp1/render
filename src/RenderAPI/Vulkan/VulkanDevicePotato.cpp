#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Derived/VulkanPotato.h"

Potato* Device::CreatePotato(const ResourceName& debugName, const bool isMain)
{
    return new VulkanPotato(debugName, isMain);
}

void Device::BeginPotato(Potato* potato)
{
    VulkanPotato* devicePotato = (VulkanPotato*)potato;
    devicePotato->Begin();
}

void Device::EndPotato(Potato* potato)
{
    VulkanPotato* devicePotato = (VulkanPotato*)potato;
    devicePotato->End();
}