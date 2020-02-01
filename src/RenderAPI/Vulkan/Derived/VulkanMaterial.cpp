#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanMaterial.h"
#include "RenderAPI/Vulkan/Derived/VulkanTexture.h"
#include "RenderAPI/Vulkan/Derived/VulkanTextureSampler.h"
#include "RenderAPI/Vulkan/Derived/VulkanShaderCode.h"
#include "RenderAPI/Vulkan/Derived/VulkanPipelineState.h"
#include "RenderAPI/Vulkan/Derived/VulkanBuffer.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/CommandBuffer.h"
#include "RenderAPI/Vulkan/Abstractions/DescriptorSetChain.h"
#include "RenderAPI/Vulkan/Util/VulkanBindFinder.h"
#include "RenderAPI/Vulkan/Vulkan.h"

#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Device.h"

VulkanMaterial::VulkanMaterial(VulkanPipelineState* pipeline, const MaterialSetup& materialSetup/*, const MaterialSlots& materialSlots*/)
    : Material(materialSetup/*, materialSlots*/)
{
    LogicalDevice& logicalDevice = gVulkan.m_logicalDevice;
    VkDevice vkLogicalDevice = gVulkan.GetVkDevice();
    size_t numSwapIndex = gVulkan.m_swapChain.GetNum();

    if (!strcmp(materialSetup.m_name.c_str(), "bob.md5mesh-material#0"))
        numSwapIndex = numSwapIndex;

    // reflect bindings once
    const VulkanPipelineStateVariantData* variantData = pipeline->GetDefault();
    VulkanBindFinder shaderBindings[num_ShaderType];
    for (size_t shaderType = 0; shaderType < num_ShaderType; ++shaderType)
        shaderBindings[shaderType].Init(materialSetup.m_name.c_str(), variantData, (ShaderType)shaderType);

    // create descriptor sets for swap chain
    m_descriptorSet.Init(vkLogicalDevice, gVulkan.m_descriptorSetLayout[Vulkan::DescriptorSet_Material].Get(), gVulkan.m_descriptorPool[Vulkan::DescriptorSet_Material].Get(), Vulkan::DescriptorSet_Material, numSwapIndex);

    for(VkDescriptorSet vkDescriptorSet : m_descriptorSet.m_descriptorSets)
    {
        char name[256];
        sprintf_s(name, "%s-ds", materialSetup.m_name.c_str());
        gVulkan.SetObjectName(VK_OBJECT_TYPE_DESCRIPTOR_SET, (uint64_t)vkDescriptorSet, name);
    }

    // uniform buffers
    m_uniformSlots.m_slots.reserve(materialSetup.m_constantBufferSetup.size());
    for (int i = 0; i < materialSetup.m_constantBufferSetup.size(); ++i)
    {
        const MaterialSetup::ConstantBufferSetup& cbSetup = materialSetup.m_constantBufferSetup[i];

        if (shaderBindings[cbSetup.m_shaderType].Find(SPV_REFLECT_DESCRIPTOR_TYPE_UNIFORM_BUFFER, cbSetup.m_bufferName, false) == -1)
        {
            Log("WARNING: material %s shaderType %d constant buffer %s missing (likely optimised out)\n", materialSetup.m_name.c_str(), cbSetup.m_shaderType, cbSetup.m_bufferName);
        }
        else
        {
            char name[256];
            sprintf_s(name, "%s-ub-%d-%s", materialSetup.m_name.c_str(), i, cbSetup.m_shaderType == ShaderType_Vert ? "vcb" : "fcb");

            m_uniformSlots.m_slots.resize(m_uniformSlots.m_slots.size() + 1);
            BufferSlotArray::Slot& ubSlot = m_uniformSlots.m_slots.back();

            ubSlot.m_name = cbSetup.m_bufferName;
            ubSlot.m_id = shaderBindings[cbSetup.m_shaderType].Find(SPV_REFLECT_DESCRIPTOR_TYPE_UNIFORM_BUFFER, ubSlot.m_name, true);
            ubSlot.m_shaderType = cbSetup.m_shaderType;
            ubSlot.m_buffer.Init(&gVulkan.m_logicalDevice, gVulkan.m_tempCommandBuffer, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, nullptr, cbSetup.m_num, name);

            // TODO: surely we can avoid this map and copy the data in?
            BYTE* dstData = ubSlot.m_buffer.Map();
            memcpy(dstData, cbSetup.m_bytes, cbSetup.m_num);
            ubSlot.m_buffer.Unmap();
        }
    }

    // storage buffers
    m_storageSlots.m_slots.reserve(materialSetup.m_storageBufferSetup.size());
    for (int i = 0; i < materialSetup.m_storageBufferSetup.size(); ++i)
    {
        const MaterialSetup::StorageBufferSetup& sbSetup = materialSetup.m_storageBufferSetup[i];

        if (shaderBindings[sbSetup.m_shaderType].Find(SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_BUFFER, sbSetup.m_bufferName, false) == -1)
        {
            Log("WARNING: material %s shaderType %d storage buffer %s missing (likely optimised out)\n", materialSetup.m_name.c_str(), sbSetup.m_shaderType, sbSetup.m_bufferName);
        }
        else
        {
            char name[256];
            sprintf_s(name, "%s-sb-%d-%s", materialSetup.m_name.c_str(), i, sbSetup.m_shaderType == ShaderType_Vert ? "vcb" : "fcb");

            m_storageSlots.m_slots.resize(m_storageSlots.m_slots.size() + 1);
            BufferSlotArray::Slot& sbSlot = m_storageSlots.m_slots.back();

            sbSlot.m_name = sbSetup.m_bufferName;
            sbSlot.m_id = shaderBindings[sbSetup.m_shaderType].Find(SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_BUFFER, sbSlot.m_name, true);
            sbSlot.m_shaderType = sbSetup.m_shaderType;
            sbSlot.m_buffer.Init(&gVulkan.m_logicalDevice, gVulkan.m_tempCommandBuffer, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, nullptr, sbSetup.m_numStructs * sbSetup.m_structSize, name);
        }
    }

    // setup m_textureSlots[] once
    bool writtenAnyTextures = false;
    for (size_t shaderType = 0; shaderType < num_ShaderType; ++shaderType)
    {
        const VulkanShaderCode* code = static_cast<const VulkanShaderCode*>(variantData->m_code[shaderType].get());

        for (const MaterialTextureSetup& textureSetup : materialSetup.m_textures[shaderType])
        {
            uint32_t bindingID = -1;

            if (textureSetup.m_materialSlotName == nullptr && textureSetup.m_materialSlotID != -1)
            {
                // fallback until Pass supports names
                int offset = (shaderType == ShaderType_Vert) ? Vulkan::MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture : Vulkan::MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture;
                bindingID = offset + textureSetup.m_materialSlotID;
            }
            else
            {
                bindingID = shaderBindings[shaderType].Find(SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLED_IMAGE, textureSetup.m_materialSlotName, true);
            }

            assertm(bindingID != -1, "material %s failed to find binding %s, see bindings[] above", materialSetup.m_name.c_str(), textureSetup.m_materialSlotName);

            TextureSlot slot;
            slot.m_binding = bindingID;
            slot.m_viewData = textureSetup.m_viewData;
            if (textureSetup.m_stencilRead)
                slot.m_viewData.m_flags |= TextureViewData::Flag_StencilRead;
            slot.m_readOnly = textureSetup.m_dsReadOnly;
            slot.m_texture = textureSetup.m_existingTexture;
            slot.m_sampler = Device::Get()->CreateTextureSampler(textureSetup.m_sampler, slot.m_texture->GetNumMips());
            m_textureSlots.push_back(slot);

            TextureManager::AddRef(slot.m_texture);

            writtenAnyTextures = true;
        }
    }

    // setup m_customSamplers[]
    m_customSamplers.reserve(materialSetup.m_customSamplerSetup.size());
    for (int i = 0; i < materialSetup.m_customSamplerSetup.size(); ++i)
    {
        const MaterialSetup::CustomSamplerSetup& csSetup = materialSetup.m_customSamplerSetup[i]; // these should all use 'setup?'

        if (shaderBindings[/*sbSetup.m_shaderType*/ShaderType::ShaderType_Frag].Find(SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLER, csSetup.m_name, false) == -1)
        {
            Log("WARNING: material %s shaderType %d sampler %s missing (likely optimised out)\n", materialSetup.m_name.c_str(), /*sbSetup.m_shaderType*/ShaderType::ShaderType_Frag, csSetup.m_name);
        }
        else
        {
            char name[256];
            sprintf_s(name, "%s-cs-%d-%s", materialSetup.m_name.c_str(), i, /*csSetup.m_shaderType == ShaderType_Vert ? "vcb" : */"fcb");

            m_customSamplers.resize(m_customSamplers.size() + 1);
            CustomSamplerSlot& csSlot = m_customSamplers.back();

            //csSlot.m_name = csSetup.m_name;
            csSlot.m_binding = shaderBindings[/*sbSetup.m_shaderType*/ShaderType::ShaderType_Frag].Find(SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLER, csSetup.m_name, true);
            //sbSlot.m_shaderType = sbSetup.m_shaderType;
            csSlot.m_sampler = Device::Get()->CreateTextureSampler(csSetup.m_samplerSetup, /*slot.m_texture->GetMipLevels()*/1); // TODO: last param shouldn't exit
        }
    }

    // do all the descriptor writes *once* (associate binding ids with buffers)
    for (size_t swapIndex = 0; swapIndex < numSwapIndex; ++swapIndex)
    {
        // for DescriptorSet indices, see setup of m_materialDescriptorSetLayout in Device::InitDescriptorSetLayout()
        DescriptorSetChain::DescriptorWrites descriptorWrites(m_descriptorSet.Get(swapIndex));

        //
        for (const TextureSlot& slot : m_textureSlots)
            WriteTexture(slot, swapIndex, descriptorWrites);

        // constant buffers will be uploaded from UploadIfDirty()
        for (BufferSlotArray::Slot& ubSlot : m_uniformSlots.m_slots)
            ubSlot.m_buffer.WriteUniformBufferDescriptor(descriptorWrites, (int)ubSlot.m_id, swapIndex);

        // same for storage buffers
        for (BufferSlotArray::Slot& sbSlot : m_storageSlots.m_slots)
            sbSlot.m_buffer.WriteStorageBufferDescriptor(descriptorWrites, (int)sbSlot.m_id, swapIndex);

        // same for custom samplers
        for (CustomSamplerSlot& sbSlot : m_customSamplers)
            WriteCustomSampler(sbSlot, swapIndex, descriptorWrites);

        // write descriptors
        m_descriptorSet.Write(vkLogicalDevice, descriptorWrites, gVulkan.m_descriptorSetLayout[Vulkan::DescriptorSet_Material]);
    }

    // catch "Descriptor Set 0x<> bound but it was never updated. You may want to either update it or not bind it."
    assertm(writtenAnyTextures || m_uniformSlots.m_slots.size() || m_storageSlots.m_slots.size(), "Material has no textures of ubos, vkUpdateDescriptorSets() will write 0 descriptors then will fail on use saying \"bound but it was never updated\"");
}

VulkanMaterial::~VulkanMaterial()
{
    for (TextureSlot& slot : m_textureSlots)
    {
        if (slot.m_texture->GetName() == "h_01_wa__triss_d01.png")
            printf("plap\n");

        TextureManager::Free(slot.m_texture);

        delete slot.m_sampler;
    }

    for (CustomSamplerSlot& slot : m_customSamplers)
        delete slot.m_sampler;

    m_descriptorSet.Done();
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
    dynamicOffsets.reserve(3); // push_back() showed up in profile without this :S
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

void VulkanMaterial::WriteTexture(const TextureSlot& slot, size_t swapIndex, DescriptorSetChain::DescriptorWrites& descriptorWrites)
{
    VulkanTexture* deviceTexture = (VulkanTexture*)slot.m_texture;
    VulkanTextureSampler* deviceSampler = (VulkanTextureSampler*)slot.m_sampler;

    switch (slot.m_texture->GetType())
    {
    case Texture::RenderTarget:
#ifdef USE_BUFFER_PER_SWAP_INDEX
        assert(deviceTexture->GetNumImages() == gVulkan.m_swapChain.GetNum());
        break;
#else
        // fall through
#endif
    default:
        assert(deviceTexture->GetNumImages() == 1);
        swapIndex = 0;
        break;
    }

#ifdef IMAGE_FORCE_GENERAL
    VkImageLayout layout = VK_IMAGE_LAYOUT_GENERAL;
#else
    VkImageLayout layout;
    if (slot.m_texture->GetType() == Texture::DepthBuffer)
    {
        if (slot.m_readOnly)
            layout = VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_STENCIL_ATTACHMENT_OPTIMAL_KHR;
        else
            layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
    }
    else
        layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
#endif

    VkImageView vkImageView;
    //if (slot.m_stencilRead)
    //    vkImageView = deviceTexture->GetRStencilVkImageView(slot.m_viewData, swapIndex);
    //else
        vkImageView = deviceTexture->GetRVkImageView(slot.m_viewData, swapIndex);

    descriptorWrites.SetCombinedImageAndSampler(
        slot.m_binding,
        deviceSampler->m_imageSampler.m_vkSampler,
        vkImageView,
        layout);
}

void VulkanMaterial::WriteCustomSampler(const CustomSamplerSlot& slot, size_t swapIndex, DescriptorSetChain::DescriptorWrites& descriptorWrites)
{
    VulkanTextureSampler* deviceSampler = (VulkanTextureSampler*)slot.m_sampler;

    descriptorWrites.SetSampler(
        slot.m_binding,
        deviceSampler->m_imageSampler.m_vkSampler);
}