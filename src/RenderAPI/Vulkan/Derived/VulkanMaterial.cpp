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
#include "RenderAPI/Vulkan/Abstractions/VulkanDebug.h"
#include "RenderAPI/Vulkan/Util/VulkanBindFinder.h"
#include "RenderAPI/Vulkan/Util/DescriptorPoolManager/Manager.h"
#include "RenderAPI/Vulkan/Util/DescriptorPoolManager/Options.h"
#include "RenderAPI/Vulkan/Vulkan.h"

#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Device.h"

// these needn't be fatal, but since we reflect an optimised shader, there's really no reason that symbols should be missing
#define DEBUG_ASSERT_ON_MISSING_BINDING

#define USE_PIPELINE_DESCRIPTOR_SETS
#define USE_DYNAMIC_POOLS

#if defined(USE_PIPELINE_DESCRIPTOR_SETS) && !defined(USE_DYNAMIC_POOLS)
static constexpr size_t MaxPools = 1024;
DescriptorPool g_descriptorPools[MaxPools];
size_t g_numPools = 0;
#endif

#ifdef USE_DYNAMIC_POOLS
//DescriptorPoolManager g_poolManager; // TODO: move me to gVulkan
#endif

VulkanMaterial::VulkanMaterial(VulkanPipelineState* pipeline, const MaterialSetup& materialSetup/*, const MaterialSlots& materialSlots*/)
    : Material(materialSetup/*, materialSlots*/)
{
    LogicalDevice& logicalDevice = gVulkan.m_logicalDevice;
    VkDevice vkLogicalDevice = gVulkan.GetVkDevice();
    size_t numSwapIndex = gVulkan.m_swapChain.GetNum();

    //if (!strcmp(materialSetup.m_name.c_str(), "DebugQuad"))
    //    numSwapIndex = numSwapIndex;

    // reflect bindings once, from the unoptimised compile
    const VulkanPipelineStateVariantData* variantData = pipeline->GetReflectionVariant();
    VulkanBindFinder shaderBindings[num_ShaderType];
    for (size_t shaderType = 0; shaderType < num_ShaderType; ++shaderType)
        shaderBindings[shaderType].Init(materialSetup.m_name.c_str(), variantData, (ShaderType)shaderType);

    #ifdef USE_PIPELINE_DESCRIPTOR_SETS
    // feels slightly weird that we use the DSL from the variant, rather than building it from the MaterialSetup struct here
    // we're committing to refelection based lookup though.
    // there is potentially more scope for DSL reuse if we follow the struct, it seems fine to overestimate (ie. declare descriptors you don't use)

    const DescriptorSetLayout* descriptorSetLayout = variantData->m_descriptorSetLayout;

    #ifdef USE_DYNAMIC_POOLS
    DescriptorPoolManager* descriptorPoolManager = gVulkan.m_descriptorPoolManager;
    DescriptorPoolManager::CompatabilityHashType poolHash;
    DescriptorPool* pool = m_descriptorSetPool = descriptorPoolManager->FindOrCreatePool(variantData->m_descriptorSetLayout, 0, &poolHash);
    assert(m_descriptorSetPool);
    #else
    assert(g_numPools < MaxPools);
    DescriptorPool* pool = &g_descriptorPools[g_numPools++];
    pool->Init(vkLogicalDevice, poolSizes, descriptorSetLayout);
    m_descriptorSetPool = pool;
    #endif

    char materialName[256];
    sprintf(materialName, "%08x %s", poolHash, materialSetup.m_name.c_str());
    #else
    // create descriptor sets for swap chain
    m_descriptorSet.Init(&logicalDevice, gVulkan.m_descriptorSetLayout[Vulkan::DescriptorSet_Material].Get(), gVulkan.m_descriptorPool[Vulkan::DescriptorSet_Material].Get(), Vulkan::DescriptorSet_Material, numSwapIndex, materialSetup.m_name.c_str());

    for(VkDescriptorSet vkDescriptorSet : m_descriptorSet.m_descriptorSets)
    {
        char name[256];
        sprintf(name, "%s-ds", materialSetup.m_name.c_str());
        VulkanDebug::SetObjectName(VK_OBJECT_TYPE_DESCRIPTOR_SET, (uint64_t)vkDescriptorSet, name);
    }

    const char* materialName = materialSetup.m_name.c_str()); // untested path
    #endif

    // uniform buffers
    m_uniformSlots.m_slots.reserve(materialSetup.m_constantBufferSetup.size());
    for (size_t i = 0; i < materialSetup.m_constantBufferSetup.size(); ++i)
    {
        const MaterialSetup::ConstantBufferSetup& setup = materialSetup.m_constantBufferSetup[i];

        if (shaderBindings[setup.m_shaderType].Find(SPV_REFLECT_DESCRIPTOR_TYPE_UNIFORM_BUFFER, setup.m_bufferName, false) == -1)
        {
            Log("WARNING: material %s shaderType %d constant buffer %s missing (likely optimised out)\n", materialName, setup.m_shaderType, setup.m_bufferName);
            shaderBindings[setup.m_shaderType].DumpBindings(materialName, setup.m_shaderType, nullptr);
            #ifdef DEBUG_ASSERT_ON_MISSING_BINDING
            assert(false);
            #endif
        }
        else
        {
            char name[256];
            sprintf(name, "%s-ub-%d-%s", materialName, (int)i, setup.m_shaderType == ShaderType_Vert ? "vcb" : "fcb");

            m_uniformSlots.m_slots.resize(m_uniformSlots.m_slots.size() + 1);
            BufferSlotArray::Slot& slot = m_uniformSlots.m_slots.back();

            slot.m_name = setup.m_bufferName;
            slot.m_binding = shaderBindings[setup.m_shaderType].Find(SPV_REFLECT_DESCRIPTOR_TYPE_UNIFORM_BUFFER, slot.m_name, true);
            slot.m_shaderType = setup.m_shaderType;
            slot.m_buffer.Init(&gVulkan.m_logicalDevice, gVulkan.m_tempCommandBuffer, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, nullptr, setup.m_num, name);

            // TODO: surely we can avoid this map and copy the data in?
            byte* dstData = slot.m_buffer.Map();
            memcpy(dstData, setup.m_bytes, setup.m_num);
            slot.m_buffer.Unmap();
        }
    }

    // storage buffers
    m_storageSlots.m_slots.reserve(materialSetup.m_storageBufferSetup.size());
    for (size_t i = 0; i < materialSetup.m_storageBufferSetup.size(); ++i)
    {
        const MaterialSetup::StorageBufferSetup& setup = materialSetup.m_storageBufferSetup[i];

        if (shaderBindings[setup.m_shaderType].Find(SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_BUFFER, setup.m_bufferName, false) == -1)
        {
            Log("WARNING: material %s shaderType %d storage buffer %s missing (likely optimised out)\n", materialName, setup.m_shaderType, setup.m_bufferName);
            shaderBindings[setup.m_shaderType].DumpBindings(materialName, setup.m_shaderType, nullptr);
            #ifdef DEBUG_ASSERT_ON_MISSING_BINDING
            assert(false);
            #endif
        }
        else
        {
            char name[256];
            sprintf(name, "%s-sb-%d-%s", materialName, (int)i, setup.m_shaderType == ShaderType_Vert ? "vcb" : "fcb");

            m_storageSlots.m_slots.resize(m_storageSlots.m_slots.size() + 1);
            BufferSlotArray::Slot& slot = m_storageSlots.m_slots.back();

            slot.m_name = setup.m_bufferName;
            slot.m_binding = shaderBindings[setup.m_shaderType].Find(SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_BUFFER, slot.m_name, true);
            slot.m_shaderType = setup.m_shaderType;
            slot.m_buffer.Init(&gVulkan.m_logicalDevice, gVulkan.m_tempCommandBuffer, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, nullptr, setup.m_numStructs * setup.m_structSize, name);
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
                #ifdef FALLBACK_USE_LEGACY_LAYOUT
                // fallback until Pass supports names
                int offset = (shaderType == ShaderType_Vert) ? LegacyFixedMaterialLayout::MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture : LegacyFixedMaterialLayout::MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture;
                bindingID = offset + textureSetup.m_materialSlotID;
                #else
                assert(0); // we rely on reflection now
                #endif
            }
            else
            {
                bindingID = shaderBindings[shaderType].Find(SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLED_IMAGE, textureSetup.m_materialSlotName, true);
            }

            assertm(bindingID != -1, "material %s failed to find binding %s, see bindings[] above", materialName, textureSetup.m_materialSlotName);

            TextureSlot slot;
            // no name?
            slot.m_binding = bindingID;
            slot.m_viewData = textureSetup.m_viewData;
            if (textureSetup.m_stencilRead)
                slot.m_viewData.m_flags |= TextureViewData::Flag_StencilRead;
            slot.m_readOnly = textureSetup.m_dsReadOnly;
            slot.m_texture = static_cast<VulkanTexture*>(textureSetup.m_existingTexture);
            slot.m_sampler = Device::Get()->CreateTextureSampler(textureSetup.m_sampler);
            m_textureSlots.push_back(slot);

            TextureManager::AddRef(slot.m_texture);

            writtenAnyTextures = true;
        }
    }

    // setup m_customSamplers[]
    m_customSamplers.reserve(materialSetup.m_customSamplerSetup.size());
    for (size_t i = 0; i < materialSetup.m_customSamplerSetup.size(); ++i)
    {
        const MaterialSetup::CustomSamplerSetup& setup = materialSetup.m_customSamplerSetup[i]; // these should all use 'setup?'

        if (shaderBindings[setup.m_shaderType].Find(SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLER, setup.m_bufferName, false) == -1)
        {
            Log("WARNING: material %s shaderType %d sampler %s missing (likely optimised out)\n", materialName, /*setup.m_shaderType*/ShaderType::ShaderType_Frag, setup.m_bufferName);
            shaderBindings[setup.m_shaderType].DumpBindings(materialName, setup.m_shaderType, nullptr);
            #ifdef DEBUG_ASSERT_ON_MISSING_BINDING
            assert(false);
            #endif
        }
        else
        {
            char name[256];
            sprintf(name, "%s-cs-%d-%s", materialName, (int)i, setup.m_shaderType == ShaderType_Vert ? "vcb" : "fcb");

            m_customSamplers.resize(m_customSamplers.size() + 1);
            CustomSamplerSlot& slot = m_customSamplers.back();

            //slot.m_bufferName = setup.m_bufferName;
            slot.m_binding = shaderBindings[setup.m_shaderType].Find(SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLER, setup.m_bufferName, true);
            slot.m_sampler = Device::Get()->CreateTextureSampler(setup.m_samplerSetup);
        }
    }

    #ifdef USE_PIPELINE_DESCRIPTOR_SETS

    char name[256];
    sprintf_s(name, "%s DescriptorPool", materialName);
    VulkanDebug::SetObjectName(VK_OBJECT_TYPE_DESCRIPTOR_POOL, (uint64_t)pool->Get(), name);

    sprintf_s(name, "%s DescriptorSet", materialName);
    descriptorPoolManager->InitDescriptorSetChain(m_descriptorSet, descriptorSetLayout, pool, Vulkan::DescriptorSet_Material, name, true);
    //m_descriptorSet.Init(
    //    &logicalDevice,
    //    descriptorSetLayout->Get(),
    //    pool->Get(),
    //    Vulkan::DescriptorSet_Material,
    //    numSwapIndex, 
    //    materialSetup.m_name.c_str());

    #endif

#if 1
    DescriptorSetChain::ChainWrites chainWrites(m_descriptorSet);

    //
    for (const TextureSlot& slot : m_textureSlots)
        WriteTexture(slot, chainWrites);

    // constant buffers will be uploaded from UploadIfDirty()
    for (BufferSlotArray::Slot& ubSlot : m_uniformSlots.m_slots)
        ubSlot.m_buffer.ChainWriteUniformBuffer(chainWrites, (int)ubSlot.m_binding);

    // same for storage buffers
    for (BufferSlotArray::Slot& ubSlot : m_storageSlots.m_slots)
        ubSlot.m_buffer.ChainWriteStorageBuffer(chainWrites, (int)ubSlot.m_binding);

    //
    for (CustomSamplerSlot& sbSlot : m_customSamplers)
        WriteCustomSampler(sbSlot, chainWrites);

    chainWrites.Write(vkLogicalDevice, *descriptorSetLayout);
#else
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
            ubSlot.m_buffer.WriteUniformBufferDescriptor(descriptorWrites, (int)ubSlot.m_binding, swapIndex);

        // same for storage buffers
        for (BufferSlotArray::Slot& sbSlot : m_storageSlots.m_slots)
            sbSlot.m_buffer.WriteStorageBufferDescriptor(descriptorWrites, (int)sbSlot.m_binding, swapIndex);

        // same for custom samplers
        for (CustomSamplerSlot& sbSlot : m_customSamplers)
            WriteCustomSampler(sbSlot, swapIndex, descriptorWrites);

        // write descriptors
        m_descriptorSet.Write(vkLogicalDevice, descriptorWrites, /*gVulkan.m_descriptorSetLayout[Vulkan::DescriptorSet_Material]*/ *descriptorSetLayout);
    }
#endif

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

    #ifdef USE_PIPELINE_DESCRIPTOR_SETS
        #ifdef USE_DYNAMIC_POOLS
        gVulkan.m_descriptorPoolManager->DoneDesciptorSetChain(m_descriptorSet, m_descriptorSetPool, true);
        #else
        m_descriptorSet.Done(&gVulkan.m_logicalDevice, m_descriptorSetPool->Get());
        #endif
    #else
    m_descriptorSet.Done(&gVulkan.m_logicalDevice, gVulkan.m_descriptorPool[Vulkan::DescriptorSet_Material].Get());
    #endif
}

void VulkanMaterial::Bind()
{
    #ifdef VULKAN_DUMP_PER_FRAME_IMAGE_REFERENCES
    Log("material refs images: ");
    for (TextureSlot& slot : m_textureSlots)
        Log("%x ", slot.m_texture->GetCurrentSwapImage().m_vkImage);
    Log("\n");
    #endif

    // upload dirty data to the *copy* command buffer (which will be run before the *curr* command buffer)
    UploadIfDirty(&gVulkan.m_logicalDevice, gVulkan.m_acquiredImageIndex);

    // descriptorSets[]
    std::array<const DescriptorSetChain*, 1> chains;
    chains[0] = &m_descriptorSet;

    // dynamicOffsets[]
    std::array<uint32_t,0> dynamicOffsets;

    // bind
    gVulkan.CMD_BindDescriptorSetsToCurrentPipeline(GetName().c_str(), Vulkan::DescriptorSet_Material, chains.data(), chains.size(), dynamicOffsets.data(), dynamicOffsets.size());
}

void VulkanMaterial::UploadIfDirty(LogicalDevice* logicalDevice, const int swapIndex)
{
    m_uniformSlots.UploadIfDirty(swapIndex);
    m_storageSlots.UploadIfDirty(swapIndex);
}

//void VulkanMaterial::WriteTexture(const TextureSlot& slot, size_t swapIndex, DescriptorSetChain::DescriptorWrites& descriptorWrites)
void VulkanMaterial::WriteTexture(const TextureSlot& slot, DescriptorSetChain::ChainWrites& chainWrites)
{
    VulkanTexture* deviceTexture = (VulkanTexture*)slot.m_texture;
    VulkanTextureSampler* deviceSampler = (VulkanTextureSampler*)slot.m_sampler;

    std::vector<VkImageView> vkImageViews;
    for (size_t i = 0; i < chainWrites.m_writes.size(); ++i)
    {
        size_t swapIndex = i;

        switch (slot.m_texture->GetType())
        {
        case Texture::RenderTarget:
            #ifdef USE_BUFFER_PER_SWAP_INDEX
            assert(deviceTexture->GetNumImages() == gVulkan.m_swapChain.GetNum());
            break;
            #else
            if (deviceTexture->IsDynamic())
            {
                assert(deviceTexture->GetNumImages() == gVulkan.m_swapChain.GetNum());
            }
            else
            {
                assert(deviceTexture->GetNumImages() == 1);
                swapIndex = 0;
            }
            break;
            #endif
        default:
            assert(deviceTexture->GetNumImages() == 1);
            swapIndex = 0;
            break;
        }

        vkImageViews.push_back(deviceTexture->GetSRV(slot.m_viewData, swapIndex));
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

#if 1
    chainWrites.SetCombinedImageSampler(
        slot.m_binding,
        deviceSampler->m_imageSampler.m_vkSampler,
        vkImageViews,
        layout);
#else
    descriptorWrites.SetCombinedImageAndSampler(
        slot.m_binding,
        deviceSampler->m_imageSampler.m_vkSampler,
        deviceTexture->GetSRV(slot.m_viewData, swapIndex),
        layout);
#endif
}

#if 1
void VulkanMaterial::WriteCustomSampler(const CustomSamplerSlot& slot, DescriptorSetChain::ChainWrites& chainWrites)
{
    VulkanTextureSampler* deviceSampler = (VulkanTextureSampler*)slot.m_sampler;

    chainWrites.SetSampler(slot.m_binding, deviceSampler->m_imageSampler.m_vkSampler);
}
#else
void VulkanMaterial::WriteCustomSampler(const CustomSamplerSlot& slot, size_t swapIndex, DescriptorSetChain::DescriptorWrites& descriptorWrites)
{
    VulkanTextureSampler* deviceSampler = (VulkanTextureSampler*)slot.m_sampler;

    descriptorWrites.SetSampler(
        slot.m_binding,
        deviceSampler->m_imageSampler.m_vkSampler);
}
#endif
