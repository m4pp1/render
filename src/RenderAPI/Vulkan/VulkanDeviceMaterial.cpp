#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Derived/VulkanMaterial.h"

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

void Device::ChangeMaterialTexture(Material* material, const size_t id, Texture* texture, bool justCurrentSwapIndex)
{
    VulkanMaterial* deviceMaterial = (VulkanMaterial*)material;
    VulkanTexture* deviceTexture = (VulkanTexture*)texture;
    int firstSwapIndex = (justCurrentSwapIndex) ? gVulkan.m_acquiredImageIndex : 0;
    int numSwapIndex = (justCurrentSwapIndex) ? 1 : gVulkan.m_swapChain.GetNum();
    deviceMaterial->ChangeTexture(&gVulkan.m_logicalDevice, id, deviceTexture, firstSwapIndex, numSwapIndex);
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
