#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Derived/VulkanMaterial.h"

Material* Device::CreateMaterial(MaterialSetup& setup)
{
    MaterialSlots slots;
    setup.LoadTexturesInto(slots);

    return new VulkanMaterial(setup, slots);
}

void* Device::Map(Material* material, ShaderType shaderType, const size_t id)
{
    //assertm(gVulkan.m_isRecording == false, "cannot map a buffer during render");

    VulkanMaterial* deviceMaterial = (VulkanMaterial*)material;
    return deviceMaterial->Map(&gVulkan.m_logicalDevice, shaderType, id);
}

void Device::Unmap(Material* material, ShaderType shaderType, const size_t id)
{
    VulkanMaterial* deviceMaterial = (VulkanMaterial*)material;
    deviceMaterial->Unmap(&gVulkan.m_logicalDevice, shaderType, id);
}

// set pipeline before material
void Device::SetMaterial(Material* material, BoneMatrices* boneMatrices)
{
    VulkanMaterial* deviceMaterial = (VulkanMaterial*)material;
    deviceMaterial->Bind(boneMatrices);
}
