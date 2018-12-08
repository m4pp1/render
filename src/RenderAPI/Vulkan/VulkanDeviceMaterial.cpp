#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Derived/VulkanMaterial.h"

Material* Device::CreateMaterial(MaterialSetup& setup)
{
    return new VulkanMaterial(setup);
}

void* Device::Map(Material* material, ShaderType shaderType, const size_t id)
{
    //assertm(gVulkan.m_isRecording == false, "cannot map a buffer during render");

    VulkanMaterial* deviceMaterial = (VulkanMaterial*)material;
    return deviceMaterial->Map(&gVulkan.m_logicalDevice, id + VulkanMaterial::OffsetForShaderType(shaderType));
}

void Device::Unmap(Material* material, ShaderType shaderType, const size_t id)
{
    VulkanMaterial* deviceMaterial = (VulkanMaterial*)material;
    deviceMaterial->Unmap(&gVulkan.m_logicalDevice, id + VulkanMaterial::OffsetForShaderType(shaderType));
}

// set pipeline before material
void Device::SetMaterial(Material* material)
{
    VulkanMaterial* deviceMaterial = (VulkanMaterial*)material;
    int swapIndex = gVulkan.m_acquiredImageIndex;

    // upload dirty data to the *copy* command buffer (which will be run before the *curr* command buffer)
    deviceMaterial->UploadIfDirty(&gVulkan.m_logicalDevice, swapIndex, gVulkan.m_copyCommandBuffer);

    DescriptorSetChain descriptorSetChain = deviceMaterial->Get();
    VkDescriptorSet vkGlobalDescriptorSet   = gVulkan.m_globalDescriptorSetChain.m_descriptorSets[swapIndex];
    VkDescriptorSet vkMaterialDescriptorSet = descriptorSetChain.m_descriptorSets[swapIndex];
    VkDescriptorSet vkLightingDescriptorSet = gVulkan.m_lightingDescriptorSetChain.m_descriptorSets[swapIndex];

    std::array<VkDescriptorSet, Vulkan::num_DescriptorSet> descriptorSets =
    {
        vkGlobalDescriptorSet,
        vkMaterialDescriptorSet,
        vkLightingDescriptorSet,
    };
    for (int i = 0; i < Vulkan::num_DescriptorSet; ++i)
        assert(descriptorSets[i]);

    // TODO: do these values need to be multiplied by their size?
    std::vector<uint32_t> dynamicOffsets;
    dynamicOffsets.push_back((uint32_t)gVulkan.m_vertGlobalUniformChain.GetOffset());
    dynamicOffsets.push_back((uint32_t)gVulkan.m_lightingGlobalUniformChain.GetOffset());

    gVulkan.m_currCommandBuffer->BindDescriptorSets(
        gVulkan.m_globalPipelineLayout, // descriptor sets can be used with any pipeline with a compatible layout
        0, // first set index
        descriptorSets.size(), // number of sets
        descriptorSets.data(),
        dynamicOffsets);
}
