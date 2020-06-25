#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Derived/VulkanMaterial.h"
#include "RenderAPI/Vulkan/Derived/VulkanTexture.h"

Material* Device::CreateMaterial(PipelineState* pipeline, const MaterialSetup& setup)
{
    //MaterialSlots slots;
    //setup.LoadTexturesInto(slots);

    return new VulkanMaterial((VulkanPipelineState*)pipeline, setup/*, slots*/);
}

const size_t Device::GetMaterialUnformBufferHandle(Material* material, ShaderType shaderType, const char* name) const
{
    VulkanMaterial* deviceMaterial = (VulkanMaterial*)material;
    return deviceMaterial->GetUniformBufferHandle(shaderType, name);
}

void* Device::MapMaterialUniformBuffer(Material* material, ShaderType shaderType, const size_t id)
{
    //assertm(gVulkan.m_isRecording == false, "cannot map a buffer during render");

    VulkanMaterial* deviceMaterial = (VulkanMaterial*)material;
    return deviceMaterial->MapUniformBuffer(&gVulkan.m_logicalDevice, shaderType, id);
}

void Device::UnmapMaterialUniformBuffer(Material* material, ShaderType shaderType, const size_t id)
{
    VulkanMaterial* deviceMaterial = (VulkanMaterial*)material;
    deviceMaterial->UnmapUniformBuffer(&gVulkan.m_logicalDevice, shaderType, id);
}

const size_t Device::GetMaterialStorageBufferHandle(Material* material, ShaderType shaderType, const char* name) const
{
    VulkanMaterial* deviceMaterial = (VulkanMaterial*)material;
    return deviceMaterial->GetStorageBufferHandle(shaderType, name);
}

void* Device::MapMaterialStorageBuffer(Material* material, ShaderType shaderType, const size_t id)
{
    VulkanMaterial* deviceMaterial = (VulkanMaterial*)material;
    return deviceMaterial->MapStorageBuffer(&gVulkan.m_logicalDevice, shaderType, id);
}

void Device::UnmapMaterialStorageBuffer(Material* material, ShaderType shaderType, const size_t id)
{
    VulkanMaterial* deviceMaterial = (VulkanMaterial*)material;
    deviceMaterial->UnmapStorageBuffer(&gVulkan.m_logicalDevice, shaderType, id);
}

struct PushState
{
    VulkanTexture*  m_origTexture;
    VulkanTexture*  m_writtenTexture;
    VkImageLayout   m_layout;
};

void* Device::PushChangeMaterialTexture(Material* material, const size_t id, Texture* texture)
{
    VulkanMaterial* deviceMaterial = (VulkanMaterial*)material;
    VulkanTexture* newDeviceTexture = (VulkanTexture*)texture;
    VulkanTexture* oldDeviceTexture = deviceMaterial->TempChangeTexture(&gVulkan.m_logicalDevice, id, newDeviceTexture, gVulkan.m_acquiredImageIndex);

    Image& image = (Image&)newDeviceTexture->GetCurrentSwapImage();
    Image::SubresourceState* subresourceState = image.GetSubresourceState(0, 0);

    PushState* pushState = new PushState;
    pushState->m_origTexture = oldDeviceTexture;
    pushState->m_writtenTexture = newDeviceTexture;
    pushState->m_layout = subresourceState->m_imageLayout;

    /*image.TransitionImageLayout(
        gVulkan.m_currCommandBuffer->Get(),
        0, image.m_mipLevels,
        0, image.m_numLayers,
        image.m_format,
        subresourceState->m_imageLayout,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_IMAGE_ASPECT_COLOR_BIT);*/

    return pushState;
}

void Device::PopChangeMaterialTexture(Material* material, const size_t id, void* state)
{
    PushState* pushState = (PushState*)state;

    VulkanMaterial* deviceMaterial = (VulkanMaterial*)material;
    deviceMaterial->TempChangeTexture(&gVulkan.m_logicalDevice, id, pushState->m_origTexture, gVulkan.m_acquiredImageIndex);

    /*Image& image = (Image&)pushState->m_writtenTexture->GetCurrentSwapImage();
    image.TransitionImageLayout(
        gVulkan.m_currCommandBuffer->Get(),
        0, image.m_mipLevels,
        0, image.m_numLayers,
        image.m_format,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        pushState->m_layout,
        VK_IMAGE_ASPECT_COLOR_BIT);*/

    delete pushState;
}

// set pipeline before material
void Device::SetMaterial(Material* material)
{
    VulkanMaterial* deviceMaterial = (VulkanMaterial*)material;

    if (gVulkan.UseStateCaching)
    {
        if (gVulkan.m_lastState.m_material == deviceMaterial)
            return;
        else
            gVulkan.m_lastState.m_material = deviceMaterial;
    }

    deviceMaterial->Bind();
}
