#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanMaterial.h"
#include "RenderAPI/Vulkan/Derived/VulkanTexture.h"
#include "RenderAPI/Vulkan/Derived/VulkanTextureSampler.h"
#include "RenderAPI/Vulkan/Derived/VulkanShaderCode.h"
#include "RenderAPI/Vulkan/Derived/VulkanPipeline.h"
#include "RenderAPI/Vulkan/Derived/VulkanBuffer.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/CommandBuffer.h"
#include "RenderAPI/Vulkan/Abstractions/DescriptorSetChain.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Base/Material/MaterialSlot.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Device.h"
#include "System/Log.h"

VulkanMaterial::VulkanMaterial(VulkanPipelineState* pipeline, const MaterialSetup& materialSetup/*, const MaterialSlots& materialSlots*/)
    : Material(materialSetup/*, materialSlots*/)
{
    LogicalDevice& logicalDevice = gVulkan.m_logicalDevice;
    VkDevice vkLogicalDevice = gVulkan.GetVkDevice();
    size_t numSwapIndex = gVulkan.m_swapChain.GetNum();

    if (!strcmp(materialSetup.m_name.c_str(), "pass-mainScene-applyLightGlobal"))
        numSwapIndex = numSwapIndex;

    // experemental dumping!
    const VulkanPipelineStateVariantData* variantData = pipeline->GetDefault();
    Log("%s\n", materialSetup.m_name.c_str());
    for (size_t shaderType = 0; shaderType < num_ShaderType; ++shaderType)
    {
        const VulkanShaderCode* code = static_cast<const VulkanShaderCode*>(variantData->m_code[shaderType].get());

        std::vector<SpvReflectDescriptorBinding*> bindings;
        code->GatherBindings(bindings);

        for (const SpvReflectDescriptorBinding* binding : bindings)
            if (binding->set == Vulkan::DescriptorSet_Material)
                Log("- %s %d %s %s\n", shaderType == ShaderType_Vert ? "VP" : "FP", binding->binding, binding->type_description->type_name, binding->name);

        code = code;
    }

    m_descriptorSet.Init(vkLogicalDevice, gVulkan.m_descriptorSetLayout[Vulkan::DescriptorSet_Material].Get(), gVulkan.m_descriptorPool[Vulkan::DescriptorSet_Material].Get(), Vulkan::DescriptorSet_Material, numSwapIndex);

    for(VkDescriptorSet vkDescriptorSet : m_descriptorSet.m_descriptorSets)
    {
        char name[256];
        sprintf_s(name, "%s-ds", materialSetup.m_name.c_str());
        gVulkan.SetObjectName(VK_DEBUG_REPORT_OBJECT_TYPE_DESCRIPTOR_SET_EXT, (uint64_t)vkDescriptorSet, name);
    }

    //
    m_uniformSlots.m_slots.resize(materialSetup.m_constantBufferSetup.size());

    for (int i = 0; i < materialSetup.m_constantBufferSetup.size(); ++i)
    {
        const ConstantBufferSetup& cbSetup = materialSetup.m_constantBufferSetup[i];
        UniformBufferSlotArray::Slot& ubSlot = m_uniformSlots.m_slots[i];

        char name[256];
        sprintf_s(name, "%s-ub-%d-%s", materialSetup.m_name.c_str(), i, cbSetup.m_shaderType == ShaderType_Vert ? "vcb" : "fcb");

        ubSlot.m_id = cbSetup.m_bufferID + m_uniformSlots.GetOffsetForShaderType(cbSetup.m_shaderType);
        ubSlot.m_buffer.Init(&gVulkan.m_logicalDevice, gVulkan.m_tempCommandBuffer, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, nullptr, cbSetup.m_num, name);

        // TODO: surely we can avoid this map and copy the data in?
        BYTE* dstData = ubSlot.m_buffer.Map();
        memcpy(dstData, cbSetup.m_bytes, cbSetup.m_num);
        ubSlot.m_buffer.Unmap();
    }

    //
    m_storageSlots.m_slots.resize(materialSetup.m_storageBufferSetup.size());

    for (int i = 0; i < materialSetup.m_storageBufferSetup.size(); ++i)
    {
        const StorageBufferSetup& sbSetup = materialSetup.m_storageBufferSetup[i];
        StorageBufferSlotArray::Slot& sbSlot = m_storageSlots.m_slots[i];

        char name[256];
        sprintf_s(name, "%s-sb-%d-%s", materialSetup.m_name.c_str(), i, sbSetup.m_shaderType == ShaderType_Vert ? "vcb" : "fcb");

        sbSlot.m_id = sbSetup.m_bufferID + m_storageSlots.GetOffsetForShaderType(sbSetup.m_shaderType);
        sbSlot.m_buffer.Init(&gVulkan.m_logicalDevice, gVulkan.m_tempCommandBuffer, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, nullptr, sbSetup.m_numStructs * sbSetup.m_structSize, name);
    }

    // note: textures loaded by caller, then copied by base ctor already

    bool writtenAnyTextures = false;
    for (size_t swapIndex = 0; swapIndex < numSwapIndex; ++swapIndex)
    {
        // for DescriptorSet indices, see setup of m_materialDescriptorSetLayout in Device::InitDescriptorSetLayout()
        DescriptorSetChain::DescriptorWrites descriptorWrites(m_descriptorSet.Get(swapIndex));

        // textures first: the TextureLoaded() callback may update the uniform buffers
        int offsets[num_ShaderType] =
        {
            Vulkan::MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture,
            Vulkan::MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture,
        };

        for (size_t shaderType = 0; shaderType < num_ShaderType; ++shaderType)
        {
#if 1
            const VulkanShaderCode* code = static_cast<const VulkanShaderCode*>(variantData->m_code[shaderType].get());

            std::vector<SpvReflectDescriptorBinding*> bindings;
            code->GatherBindings(bindings);

            for (const MaterialTextureSetup& textureSetup : materialSetup.m_textures[shaderType])
            {
                uint32_t bindingID = -1;

                if (textureSetup.m_materialSlotName == nullptr && textureSetup.m_materialSlotID != -1)
                {
                    // fallback until Pass supports names
                    bindingID = offsets[shaderType] + textureSetup.m_materialSlotID;
                }
                else
                {
                    for (const SpvReflectDescriptorBinding* bind : bindings)
                    {
                        if (bind->set == Vulkan::DescriptorSet_Material &&
                            bind->descriptor_type == SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLED_IMAGE &&
                            !strcmp(bind->name, textureSetup.m_materialSlotName))
                        {
                            bindingID = bind->binding;
                        }
                    }
                }

                assert(bindingID != -1);

                // placeholder: we should probably remove MaterialSlot
                MaterialSlot slot;
                slot.Init(textureSetup);

                WriteTexture(slot, swapIndex, /*offsets[shaderType] + (int)textureSlotID*/bindingID, descriptorWrites);

                writtenAnyTextures = true;
            }

#else
            for (size_t textureSlotID = 0; textureSlotID < m_materialSlots.m_slots[shaderType].size(); ++textureSlotID, writtenAnyTextures = true)
            {
                MaterialSlot& slot = m_materialSlots.m_slots[shaderType][textureSlotID];

                if (slot.m_texture)
                    WriteTexture(slot, swapIndex, offsets[shaderType] + (int)textureSlotID, descriptorWrites);
            }
#endif
        }

        // constant buffers will be uploaded from UploadIfDirty()
        // but we can do the descriptor writes *once* here
        for (UniformBufferSlotArray::Slot& ubSlot : m_uniformSlots.m_slots)
            ubSlot.m_buffer.WriteUniformBufferDescriptor(descriptorWrites, (int)ubSlot.m_id, swapIndex);

        //
        for (StorageBufferSlotArray::Slot& sbSlot : m_storageSlots.m_slots)
            sbSlot.m_buffer.WriteStorageBufferDescriptor(descriptorWrites, (int)sbSlot.m_id, swapIndex);

        // write descriptors
        m_descriptorSet.Write(vkLogicalDevice, descriptorWrites, gVulkan.m_descriptorSetLayout[Vulkan::DescriptorSet_Material]);
    }

    // catch "Descriptor Set 0x<> bound but it was never updated. You may want to either update it or not bind it."
    assertm(writtenAnyTextures || m_uniformSlots.m_slots.size() || m_storageSlots.m_slots.size(), "Material has no textures of ubos, vkUpdateDescriptorSets() will write 0 descriptors then will fail on use saying \"bound but it was never updated\"");
}

VulkanMaterial::~VulkanMaterial()
{
    // TODO: this could be shared code
    //for (int shaderType = 0; shaderType < num_ShaderType; ++shaderType)
    //    for (MaterialSlot& slot : m_materialSlots.m_slots[shaderType])
    //        slot.Done();

    m_descriptorSet.Done();
}

void* VulkanMaterial::MapUniformBuffer(LogicalDevice* logicalDevice, const ShaderType shaderType, const size_t id)
{
    return m_uniformSlots.Map(logicalDevice, shaderType, id);
}

void VulkanMaterial::UnmapUniformBuffer(LogicalDevice* logicalDevice, const ShaderType shaderType, const size_t id)
{
    return m_uniformSlots.Unmap(logicalDevice, shaderType, id);
}

void* VulkanMaterial::MapStorageBuffer(LogicalDevice* logicalDevice, const ShaderType shaderType, const size_t id)
{
    return m_storageSlots.Map(logicalDevice, shaderType, id);
}

void VulkanMaterial::UnmapStorageBuffer(LogicalDevice* logicalDevice, const ShaderType shaderType, const size_t id)
{
    return m_storageSlots.Unmap(logicalDevice, shaderType, id);
}

void VulkanMaterial::Bind()
{
    // upload dirty data to the *copy* command buffer (which will be run before the *curr* command buffer)
    UploadIfDirty(&gVulkan.m_logicalDevice, gVulkan.m_acquiredImageIndex);

    // descriptorSets[]
    const size_t numChains = Vulkan::num_DefaultDescriptorSet;
    const DescriptorSetChain* chains[numChains];
    memset(chains, 0, sizeof(chains));

    chains[Vulkan::DescriptorSet_Global] = &gVulkan.m_globalDescriptorSetChain;
    chains[Vulkan::DescriptorSet_Material] = &m_descriptorSet;
    chains[Vulkan::DescriptorSet_Lighting] = &gVulkan.m_lightingDescriptorSetChain;

    // dynamicOffsets[]
    std::vector<uint32_t> dynamicOffsets;
    dynamicOffsets.push_back((uint32_t)gVulkan.m_vertGlobalUniformChain.GetOffset());
    dynamicOffsets.push_back((uint32_t)gVulkan.m_objectMatrixUniformChain.GetOffset());
    dynamicOffsets.push_back((uint32_t)gVulkan.m_lightingGlobalUniformChain.GetOffset());

    // bind
    gVulkan.CMD_BindDescriptorSetsToCurrentPipeline(GetName().c_str(), 0, chains, numChains, dynamicOffsets);
}

void VulkanMaterial::UploadIfDirty(LogicalDevice* logicalDevice, const int swapIndex)
{
    m_uniformSlots.UploadIfDirty(swapIndex);
    m_storageSlots.UploadIfDirty(swapIndex);
}

void VulkanMaterial::WriteTexture(const MaterialSlot& slot, size_t swapIndex, int bindingIndex, DescriptorSetChain::DescriptorWrites& descriptorWrites)
{
    VulkanTexture* deviceTexture = (VulkanTexture*)slot.m_texture;
    VulkanTextureSampler* deviceSampler = (VulkanTextureSampler*)slot.m_sampler;

    switch (slot.m_texture->GetType())
    {
    case Texture::RenderTarget:
        assert(deviceTexture->GetNumImages() == gVulkan.m_swapChain.GetNum());
        break;
    default:
        assert(deviceTexture->GetNumImages() == 1);
        swapIndex = 0;
        break;
    }

    VkImageLayout layout;
    if (slot.m_texture->GetType() == Texture::DepthBuffer)
    {
        if (slot.m_flags & MaterialSlot::Flag_DepthStencilReadOnly)
            layout = VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_STENCIL_ATTACHMENT_OPTIMAL_KHR;
        else
            layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
    }
    else
        layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

    descriptorWrites.SetImage(
        bindingIndex,
        deviceSampler->m_imageSampler.m_vkSampler,
        deviceTexture->GetRVkImageView(swapIndex),
        layout);
}
