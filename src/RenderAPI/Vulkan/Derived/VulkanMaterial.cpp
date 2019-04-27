#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanMaterial.h"
#include "RenderAPI/Vulkan/Derived/VulkanTexture.h"
#include "RenderAPI/Vulkan/Derived/VulkanTextureSampler.h"
#include "RenderAPI/Vulkan/Derived/VulkanShaderCode.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/CommandBuffer.h"
#include "RenderAPI/Vulkan/Abstractions/DescriptorSetChain.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Device.h"

#if defined(VK_REFLECTION) && defined(VK_DESCRIPTOR_SET_DEBUG_INFO)
    // preferable to default vulkan error messages
    #define VK_VALIDATE_BINDINGS
#endif

VulkanMaterial::VulkanMaterial(MaterialSetup& materialSetup)
    : Material(materialSetup)
{
    LogicalDevice& logicalDevice = gVulkan.m_logicalDevice;
    VkDevice vkLogicalDevice = gVulkan.GetVkDevice();
    size_t numSwapIndex = gVulkan.m_swapChain.GetNum();

    //if (!strcmp(materialSetup.m_name.c_str(), "body_01_wa__triss.w2mesh#3"))
    //    numSwapIndex = numSwapIndex;

    m_descriptorSet.Init(vkLogicalDevice, gVulkan.m_descriptorSetLayout[Vulkan::DescriptorSet_Material].Get(), gVulkan.m_descriptorPool[Vulkan::DescriptorSet_Material].Get(), numSwapIndex);

    for(VkDescriptorSet vkDescriptorSet : m_descriptorSet.m_descriptorSets)
    {
        char name[256];
        sprintf_s(name, "%s-ds", materialSetup.m_name.c_str());
        gVulkan.SetObjectName(VK_DEBUG_REPORT_OBJECT_TYPE_DESCRIPTOR_SET_EXT, (uint64_t)vkDescriptorSet, name);
    }

    m_uniformSlots.resize(materialSetup.m_constantBufferSetup.size());

    for (int i = 0; i < materialSetup.m_constantBufferSetup.size(); ++i)
    {
        const ConstantBufferSetup& cbSetup = materialSetup.m_constantBufferSetup[i];
        UniformBufferSlot& ubSlot = m_uniformSlots[i];

        ubSlot.m_id = cbSetup.m_bufferID + OffsetForShaderType(cbSetup.m_shaderType);

        ubSlot.m_dirty.resize(numSwapIndex);
        for (auto& dirty : ubSlot.m_dirty)
            dirty = false;

        char name[256];
        sprintf_s(name, "%s-%d-%s", materialSetup.m_name.c_str(), i, cbSetup.m_shaderType == ShaderType_Vert ? "vcb" : "fcb");

        ubSlot.m_chain.Init(&logicalDevice, numSwapIndex, 1, cbSetup.m_num, false, name);
    }

    // load textures (once!)
    for (size_t shaderType = 0; shaderType < num_ShaderType; ++shaderType)
        LoadTextureArray(materialSetup, (ShaderType)shaderType, materialSetup.m_textures[shaderType], Vulkan::MaxMaterialSamplers_Vert); // TODO: count is wrong for _Frag

    // copy defines, now MaterialSetup::TextureLoaded() has had the opportunity to add to them
    for (int shaderType = 0; shaderType < num_ShaderType; ++shaderType)
        m_defines[shaderType] = materialSetup.m_defines[shaderType];

    // constant buffers: just allocate and fill m_hostCurrData
    for (int i = 0; i < materialSetup.m_constantBufferSetup.size(); ++i)
    {
        const ConstantBufferSetup& cbSetup = materialSetup.m_constantBufferSetup[i];
        UniformBufferSlot& ubSlot = m_uniformSlots[i];

        ubSlot.m_hostCurrData = new char[cbSetup.m_num];
        memcpy(ubSlot.m_hostCurrData, cbSetup.m_bytes, cbSetup.m_num);

        for (size_t swapIndex = 0; swapIndex < numSwapIndex; ++swapIndex)
            ubSlot.m_dirty[swapIndex] = true;
    }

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
            for (size_t textureSlotID = 0; textureSlotID < m_textureSlots[shaderType].size(); ++textureSlotID, writtenAnyTextures = true)
            {
                TextureSlot& slot = m_textureSlots[shaderType][textureSlotID];

                if (slot.m_texture)
                    WriteTexture(slot, swapIndex, offsets[shaderType] + (int)textureSlotID, descriptorWrites);
            }
        }

        // constant buffers will be uploaded from UploadIfDirty()

        // write descriptors
        m_descriptorSet.Write(vkLogicalDevice, descriptorWrites);
    }

    // catch "Descriptor Set 0x<> bound but it was never updated. You may want to either update it or not bind it."
    assertm(writtenAnyTextures || m_uniformSlots.size(), "Material has no textures of ubos, vkUpdateDescriptorSets() will write 0 descriptors then will fail on use saying \"bound but it was never updated\"");
}

VulkanMaterial::~VulkanMaterial()
{
    for (UniformBufferSlot& slot : m_uniformSlots)
    {
        slot.m_chain.Done(&gVulkan.m_logicalDevice);
        delete[] slot.m_hostCurrData;
    }

    for (int shaderType = 0; shaderType < num_ShaderType; ++shaderType)
        for (TextureSlot& slot : m_textureSlots[shaderType])
            slot.Done();

    m_descriptorSet.Done();
}

void* VulkanMaterial::Map(LogicalDevice* logicalDevice, const ShaderType shaderType, const size_t id)
{
    UniformBufferSlot* uboSlot = GetUniformBufferSlot(shaderType, id);
    assert(uboSlot);

    return uboSlot->m_hostCurrData;
}

void VulkanMaterial::Unmap(LogicalDevice* logicalDevice, const ShaderType shaderType, const size_t id)
{
    UniformBufferSlot* uboSlot = GetUniformBufferSlot(shaderType, id);
    assert(uboSlot);

    for (auto& dirty : uboSlot->m_dirty)
        dirty = true;
}

#ifdef VK_VALIDATE_BINDINGS
struct BindValidator
{
    BindValidator(const Vulkan::PipelineDebugVars& pipelineDebugVars)
    {
        AddPipelineBindings(pipelineDebugVars.m_vertShaderCode);
        AddPipelineBindings(pipelineDebugVars.m_fragShaderCode);
    }

    void AddPipelineBindings(VulkanShaderCode* shaderCode)
    {
        std::vector<SpvReflectDescriptorBinding*> reflectedBindings;
        shaderCode->GatherBindings(reflectedBindings);

        for (auto reflectedBinding : reflectedBindings)
        {
            Binding binding(reflectedBinding);
            m_allBindings.push_back(binding);
        }
    }

    void ValidateDescriptorSets(const char* materialName, const DescriptorSetChain** chains, size_t numChains)
    {
        //if (!strcmp(materialName, "body_01_wa__triss.w2mesh#3"))
        //    materialName = materialName;

        for (Binding& binding : m_allBindings)
        {
            bool found = false;

            for (uint32_t set = 0; set < numChains; ++set)
            {
                const DescriptorSetChain* chain = chains[set];

                for (const DescriptorSetChain::DebugInfo& write : chain->m_debugInfo)
                {
                    if (binding.m_set == set &&
                        binding.m_binding == write.m_binding)
                    {
                        switch (write.m_type)
                        {
                        case VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER:
                        case VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC:
                            assert(binding.m_type == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER);
                            break;
                        case VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER:
                            assert(binding.m_type == VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE || binding.m_type == VK_DESCRIPTOR_TYPE_SAMPLER);
                            break;
                        default:
                            assert(0);
                        }

                        found = true;
                        break;
                    }
                }
            }

            assertm(found, "material:%s set:%d binding:%d name:%s type:%d did not have descriptor write",
                materialName,
                binding.m_set,
                binding.m_binding,
                binding.m_name,
                binding.m_type);
        }
    }

    struct Binding
    {
        Binding(const SpvReflectDescriptorBinding* reflectedBinding)
        {
            m_name = reflectedBinding->name;
            m_typeName = reflectedBinding->type_description->type_name;
            m_type = (VkDescriptorType)reflectedBinding->descriptor_type;
            m_set = reflectedBinding->set;
            m_binding = reflectedBinding->binding;
        }

        const char*         m_name;
        const char*         m_typeName;
        VkDescriptorType    m_type;
        uint32_t            m_set;
        uint32_t            m_binding;
    };

    std::vector<Binding> m_allBindings;
};
#endif

void VulkanMaterial::Bind()
{
    int swapIndex = gVulkan.m_acquiredImageIndex;

    // check if everything has been set
    #ifdef VK_VALIDATE_BINDINGS
    BindValidator validator(gVulkan.m_currPipelineDebugVars);
    #endif

    // upload dirty data to the *copy* command buffer (which will be run before the *curr* command buffer)
    UploadIfDirty(&gVulkan.m_logicalDevice, swapIndex, gVulkan.m_copyCommandBuffer);

    // descriptorSets[]
    const DescriptorSetChain* chains[Vulkan::num_DescriptorSet];
    memset(chains, 0, sizeof(chains));

    chains[Vulkan::DescriptorSet_Global] = &gVulkan.m_globalDescriptorSetChain;
    chains[Vulkan::DescriptorSet_Material] = &m_descriptorSet;
    chains[Vulkan::DescriptorSet_Lighting] = &gVulkan.m_lightingDescriptorSetChain;

    for (int i = 0; i < Vulkan::num_DescriptorSet; ++i)
        assert(chains[i]);

    #ifdef VK_VALIDATE_BINDINGS
    validator.ValidateDescriptorSets(GetName().c_str(), chains, Vulkan::num_DescriptorSet);
    #endif

    VkDescriptorSet descriptorSets[Vulkan::num_DescriptorSet];
    for (int i = 0; i < Vulkan::num_DescriptorSet; ++i)
        descriptorSets[i] = chains[i]->m_descriptorSets[swapIndex];

    // dynamicOffsets[]
    std::vector<uint32_t> dynamicOffsets;
    dynamicOffsets.push_back((uint32_t)gVulkan.m_vertGlobalUniformChain.GetOffset());
    dynamicOffsets.push_back((uint32_t)gVulkan.m_lightingGlobalUniformChain.GetOffset());

    // bind
    gVulkan.m_currCommandBuffer->BindDescriptorSets(
        gVulkan.m_globalPipelineLayout, // descriptor sets can be used with any pipeline with a compatible layout
        0, // first set index
        Vulkan::num_DescriptorSet,
        descriptorSets,
        dynamicOffsets);
}

void VulkanMaterial::UploadIfDirty(LogicalDevice* logicalDevice, const int swapIndex, CommandBuffer* commandBuffer)
{
    bool anyDirty = false;
    for (UniformBufferSlot& slot : m_uniformSlots)
        if (slot.m_dirty[swapIndex])
            anyDirty = true;

    if (anyDirty)
    {
        DescriptorSetChain::DescriptorWrites descriptorWrites(m_descriptorSet.Get(swapIndex));

        for (UniformBufferSlot& slot : m_uniformSlots)
        {
            if (slot.m_dirty[swapIndex])
            {
                UniformBufferChain& chain = slot.m_chain;
                size_t size = chain.m_buffer[swapIndex].GetSize();

                void* dstBytes = slot.m_chain.MapStagingBuffer(logicalDevice, swapIndex);
                memcpy(dstBytes, slot.m_hostCurrData, size);
                chain.UnmapStagingBufferAndCopy(logicalDevice, swapIndex, commandBuffer, false);

                chain.AddDescriptorWrite(descriptorWrites, (int)slot.m_id, swapIndex);

                slot.m_dirty[swapIndex] = false;
            }
        }

        m_descriptorSet.Write(logicalDevice->GetDevice(), descriptorWrites);
    }
}

void VulkanMaterial::LoadTextureArray(MaterialSetup& materialSetup, const ShaderType shaderType, const std::vector<MaterialTextureSetup>& textureSetupVec, const size_t limit)
{
    unsigned int requiredSlots = materialSetup.GetRequiredSlots(shaderType);

    if (requiredSlots > 0)
    {
        std::vector<TextureSlot>& textureSlots = m_textureSlots[shaderType];
        textureSlots.resize(requiredSlots);

        for (const MaterialTextureSetup& textureSetup : textureSetupVec)
        {
            TextureSlot& slot = textureSlots[textureSetup.m_materialSlotID];
            assertm(textureSetup.m_materialSlotID < limit, "too many material slots. increase MaxMaterialSamplers_X (and cbPerObjectMaterial binding id)?");

            slot.Init(textureSetup);

            materialSetup.TextureLoaded(textureSetup, slot.m_texture);
        }
    }
}

void VulkanMaterial::WriteTexture(const TextureSlot& slot, size_t swapIndex, int bindingIndex, DescriptorSetChain::DescriptorWrites& descriptorWrites)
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
        layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
    else
        layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

    descriptorWrites.SetImage(
        bindingIndex,
        deviceSampler->m_imageSampler.m_vkSampler,
        deviceTexture->GetRVkImageView(swapIndex),
        layout);
}
