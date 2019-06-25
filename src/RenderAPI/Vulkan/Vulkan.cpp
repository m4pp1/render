#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "System/Log.h"

#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Core/Light/Light.h"
#include "RenderAPI/Core/DebugUtil/Options/DebugOptions.h"
#include "RenderAPI/Base/Texture/TextureSetup.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/State/BlendState.h"
#include "RenderAPI/Base/State/DepthStencilState.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/DeviceOptions.h"

#include "RenderAPI/Vulkan/Abstractions/VulkanCommon.h"
#include "RenderAPI/Vulkan/Abstractions/DeferredDestroy.h"
#include "RenderAPI/Vulkan/Abstractions/CommandPool.h"
#include "RenderAPI/Vulkan/Abstractions/CommandBuffer.h"
#include "RenderAPI/Vulkan/Abstractions/Image.h"
#include "RenderAPI/Vulkan/Derived/VulkanRenderPass.h"
#include "RenderAPI/Vulkan/Derived/VulkanPipeline.h"
#include "RenderAPI/Vulkan/Derived/VulkanMaterial.h"
#include "RenderAPI/Vulkan/Derived/VulkanTexture.h"
#include "RenderAPI/Vulkan/Util/VulkanBindValidator.h"

#include "System/FileSystem.h"

#pragma comment(lib, "vulkan-1.lib")

const size_t PerFrameBufferSize = 1 * 1024 * 1024;

Vulkan gVulkan;

void Vulkan::Init(HWND hWnd)
{
    m_hWnd = hWnd;
    m_isRecording = false;
    m_attached = false;

    m_windowSurface.Init(&m_instance, hWnd);

    m_foundPhysicalDevice = PhysicalDevice::Find(m_instance.Get(), m_windowSurface.Get());
    m_logicalDevice.Init(gVulkan.m_foundPhysicalDevice, &m_windowSurface, m_instance.ValidationLayersEnabled());
    DeferredDestroy::Init(&m_logicalDevice, m_foundPhysicalDevice);

    m_swapChain.Init(m_foundPhysicalDevice, &m_logicalDevice, &m_windowSurface);

    m_mainCommandPool = new CommandPool(&gVulkan.m_logicalDevice, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT);
    m_tempCommandPool = new CommandPool(&gVulkan.m_logicalDevice, VK_COMMAND_POOL_CREATE_TRANSIENT_BIT | VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT);
    m_tempCommandBuffer = new CommandBuffer(gVulkan.m_logicalDevice.GetDevice(), m_tempCommandPool->Get());

    InitDescriptorSetLayout();
    InitGlobalPipelineLayout();

    m_swapChain.InitSwapChain(&m_logicalDevice);

    InitUniformBuffers();
    InitDescriptorPool();
    InitDescriptorSets();
    InitCommandBuffers();
    PFB_Init();

    InitFunctionPointers();

    m_currRenderPass = nullptr;
}

void Vulkan::PostInit()
{
}

void Vulkan::Wait()
{
    vkDeviceWaitIdle(gVulkan.m_logicalDevice.GetDevice());
}

void Vulkan::Done()
{
    assert(!m_attached);
    gVulkan.m_swapChain.DoneSwapChain();

    DoneGlobalPipelineLayout();
    DoneDescriptorSetLayout();
    DoneDescriptorSets();
    DoneDescriptorPool();
    DoneUniformBuffers();
    PFB_Done();
    delete m_tempCommandBuffer;
    delete m_tempCommandPool;
    delete m_mainCommandPool;

    m_swapChain.Done();

    DeferredDestroy::Done();

    m_logicalDevice.Done();
    m_windowSurface.Done();
}

void Vulkan::RecreateSwapChain()
{
#if 0 // idle while width|height is zero, this is impractical for me as i can't tick the wndproc
    SwapChainSupport swapChainSupport(m_foundPhysicalDevice, m_windowSurface);
    VkExtent2D extent = swapChainSupport.ChooseSwapExtent(m_hWnd);
    while (!extent.width || !extent.height)
    {

    }
#endif

    DoneCommandBuffers();
    Detach();

    Attach();
    InitCommandBuffers();
}

void Vulkan::Attach()
{
    m_swapChain.InitSwapChain(&m_logicalDevice); // on first call, we will have already done this, so it's a reattach too

    // TODO: really this should be in platform neutral code
    g_device->m_width = m_swapChain.GetExtent().width;
    g_device->m_height = m_swapChain.GetExtent().height;

    m_attached = true;
}

void Vulkan::Detach()
{
    vkDeviceWaitIdle(gVulkan.GetVkDevice());

    VulkanRenderPass::StaticDestroyVkRenderPasses();
    VulkanPipelineState::StaticInvalidatePipelines();

    // *don't* call DoneSwapChain(), the swap chain will be reused in InitSwapChain() if this is a reattach event

    m_attached = false;
}

//
// DescriptorSetLayout: effectively part of of GraphicsPipeline, describing its descriptor inputs.
// however, it's also used as input to the DescriptorSet
//

void Vulkan::InitDescriptorSetLayout()
{
    // DescriptorSet_Global
    {
        DescriptorSetLayout::Bindings bindings;

        bindings.AddUniformBuffers(GlobalDescriptorSetBinding_VertGlobalUniforms,   1, VkShaderStageFlagBits(VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT), true);
        bindings.AddUniformBuffers(GlobalDescriptorSetBinding_ObjectMatrixUniforms, 1, VK_SHADER_STAGE_VERTEX_BIT, false);

        m_descriptorSetLayout[DescriptorSet_Global].Init(&m_logicalDevice, bindings, "global");
    }

    // DescriptorSet_Material
    // the intention is that m_materialDescriptorSetLayout is compatible with all material types
    // so this holds the maximum amount of bindings we could ever need
    {
        DescriptorSetLayout::Bindings bindings;
        
        for (size_t i = 0; i < MaxMaterialSamplers_Vert; ++i)
            bindings.AddSamplerLayouts(MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture   + (int)i, 1, VK_SHADER_STAGE_VERTEX_BIT);

        for(size_t i = 0; i < MaxMaterialSamplers_Frag; ++i)
            bindings.AddSamplerLayouts(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture   + (int)i, 1, VK_SHADER_STAGE_FRAGMENT_BIT);

        for (size_t i = 0; i < MaxMaterialUniformBuffers_Vert; ++i)
            bindings.AddUniformBuffers(MaterialDescriptorSetBinding_FirstVertMaterialUniformBuffer + (int)i, 1, VK_SHADER_STAGE_VERTEX_BIT, false);

        for (size_t i = 0; i < MaxMaterialUniformBuffers_Frag; ++i)
            bindings.AddUniformBuffers(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + (int)i, 1, VK_SHADER_STAGE_FRAGMENT_BIT, false);

        m_descriptorSetLayout[DescriptorSet_Material].Init(&m_logicalDevice, bindings, "material");
    }

    // DescriptorSet_Lighting
    {
        DescriptorSetLayout::Bindings bindings;

        bindings.AddUniformBuffers(LightingDescriptorSetBinding_LightingUniforms, 1, VK_SHADER_STAGE_FRAGMENT_BIT, true);

        m_descriptorSetLayout[DescriptorSet_Lighting].Init(&m_logicalDevice, bindings, "lighting");
    }

    // DescriptorSet_Skinning
    {
        DescriptorSetLayout::Bindings bindings;

        bindings.AddUniformBuffers(SkinningDescriptorSetBindings_BoneMatrices, 1, VK_SHADER_STAGE_VERTEX_BIT, false);

        m_descriptorSetLayout[DescriptorSet_Skinning].Init(&m_logicalDevice, bindings, "skinning");
    }

    // DescriptorSet_Misc
    {
        DescriptorSetLayout::Bindings bindings;

        bindings.AddStorageBuffers(MiscDescriptorSetBindings_DeferredLightIndex, 1, VK_SHADER_STAGE_FRAGMENT_BIT, false);
        bindings.AddStorageBuffers(MiscDescriptorSetBindings_DeferredLights, 1, VK_SHADER_STAGE_FRAGMENT_BIT, false);

        m_descriptorSetLayout[DescriptorSet_Misc].Init(&m_logicalDevice, bindings, "misc");
    }
}

void Vulkan::DoneDescriptorSetLayout()
{
    for(size_t i = 0; i < num_DescriptorSet; ++i)
        m_descriptorSetLayout[i].Done(GetVkDevice());
}

//
// UniformBuffers: largely recycling Buffer here.
// note: 
// - we've chosen HOST_VISIBLE which is slow, but i guess easier to map.
// - we /may/ be better off avoiding this, and writing via staging & command buffer instead
// - or vkCmdUpdateBuffers() "The source data is copied from the user pointer to the command buffer when the command is called"
//   but "is only allowed outside of a render pass"
// - or using push constants, which seem to have limited size
//

void Vulkan::InitUniformBuffers()
{
    size_t numSwapIndex = m_swapChain.GetNum();

    m_vertGlobalUniformChain.Init(&m_logicalDevice, MaxViews, numSwapIndex, true, "VertGlobal");
    m_lightingGlobalUniformChain.Init(&m_logicalDevice, MaxViews, numSwapIndex, true, "LightingGlobal");
    m_skinningNullUniformChain.Init(&m_logicalDevice, MaxViews, numSwapIndex, false, "SkinningNull");

    static_assert(sizeof(PerObjectData) * MaxObjectsPerScene <= 65536, "exceeded UBO size, consider SSBO or adjust constants");
    m_objectMatrixUniformChain.Init(&m_logicalDevice, numSwapIndex, 1, sizeof(PerObjectData) * MaxObjectsPerScene, false, "PerObjectData");
}

void Vulkan::DoneUniformBuffers()
{
    m_vertGlobalUniformChain.Done(&m_logicalDevice);
    m_lightingGlobalUniformChain.Done(&m_logicalDevice);
    m_skinningNullUniformChain.Done(&m_logicalDevice);
    m_objectMatrixUniformChain.Done(&m_logicalDevice);
}

//
// DescriptorPool (to hold our descriptors)
// https://github.com/SaschaWillems/Vulkan/blob/master/examples/triangle/triangle.cpp suggests we can get away with a single descriptor pool
// to "tell the API the number of max. requested descriptors per type", which sounds less annoying.
//

void Vulkan::InitDescriptorPool()
{
    size_t numSwapIndex = m_swapChain.GetNum();

    {
        DescriptorSets descriptorSet = DescriptorSet_Global;
        DescriptorPool::PoolSizes poolSizes(numSwapIndex, 1);
        poolSizes.AddUniformBuffers(1, true);   // GlobalDescriptorSetBinding_VertGlobalUniforms
        poolSizes.AddUniformBuffers(1, false);  // GlobalDescriptorSetBinding_ObjectMatrixUniforms

        m_descriptorPool[descriptorSet].Init(GetVkDevice(), poolSizes, gVulkan.m_descriptorSetLayout[descriptorSet]);
    }

    {
        DescriptorSets descriptorSet = DescriptorSet_Material;
        DescriptorPool::PoolSizes poolSizes(numSwapIndex, MaxMaterials);
        poolSizes.AddUniformBuffers(MaxMaterialUniformBuffers_Total, false);    // per material: MaxMaterialUniformBuffers_Total uniform buffers
        poolSizes.AddSamplerLayouts(MaxMaterialSamplers_Total);                 // per material: MaxMaterialSamplers_Total samplers

        m_descriptorPool[descriptorSet].Init(GetVkDevice(), poolSizes, gVulkan.m_descriptorSetLayout[descriptorSet]);
    }

    {
        DescriptorSets descriptorSet = DescriptorSet_Lighting;
        DescriptorPool::PoolSizes poolSizes(numSwapIndex, 1);
        poolSizes.AddUniformBuffers(1, true);    // LightingDescriptorSetBinding_LightingUniforms

        m_descriptorPool[descriptorSet].Init(GetVkDevice(), poolSizes, gVulkan.m_descriptorSetLayout[descriptorSet]);
    }

    {
        DescriptorSets descriptorSet = DescriptorSet_Skinning;
        DescriptorPool::PoolSizes poolSizes(numSwapIndex, MaxSkinnedObjects);
        poolSizes.AddUniformBuffers(1, false);  // SkinningDescriptorSetBindings_BoneMatrices

        m_descriptorPool[descriptorSet].Init(GetVkDevice(), poolSizes, gVulkan.m_descriptorSetLayout[descriptorSet]);
    }

    {
        DescriptorSets descriptorSet = DescriptorSet_Misc;
        DescriptorPool::PoolSizes poolSizes(numSwapIndex, 1);
        poolSizes.AddStorageBuffers(1, false);  // MiscDescriptorSetBindings_DeferredLightIndex
        poolSizes.AddStorageBuffers(1, false);  // MiscDescriptorSetBindings_DeferredLights

        m_descriptorPool[descriptorSet].Init(GetVkDevice(), poolSizes, gVulkan.m_descriptorSetLayout[descriptorSet]);
    }
}

void Vulkan::DoneDescriptorPool()
{
    for (size_t i = 0; i < num_DescriptorSet; ++i)
        m_descriptorPool[i].Done(GetVkDevice());
}

//
// DescriptorSets (nb. freed with descriptor pool)
// these are all the 'uniform + texture' inputs to a GraphicsPipeline
//

void Vulkan::InitDescriptorSets()
{
    VkDevice vkLogicalDevice = GetVkDevice();
    size_t numSwapImages = m_swapChain.GetNum();

    // DescriptorSet_Global
    // - for each swapImage: bind in each uniform buffer at its appropriate index
    {
        DescriptorSets descriptorSetIndex = DescriptorSet_Global;
        DescriptorSetChain& descriptorSetChain = m_globalDescriptorSetChain;

        descriptorSetChain.Init(vkLogicalDevice, m_descriptorSetLayout[descriptorSetIndex].Get(), m_descriptorPool[descriptorSetIndex].Get(), descriptorSetIndex, numSwapImages);

        for (size_t i = 0; i < numSwapImages; i++)
        {
            DescriptorSetChain::DescriptorWrites descriptorWrites(descriptorSetChain.m_descriptorSets[i]);
            m_vertGlobalUniformChain.AddDescriptorWrite(descriptorWrites, GlobalDescriptorSetBinding_VertGlobalUniforms, i);
            m_objectMatrixUniformChain.AddDescriptorWrite(descriptorWrites, GlobalDescriptorSetBinding_ObjectMatrixUniforms, i);

            descriptorSetChain.Write(vkLogicalDevice, descriptorWrites, m_descriptorSetLayout[Vulkan::DescriptorSet_Global]);
        }
    }

    // DescriptorSet_Material is handled in VulkanMaterial.h

    // DescriptorSet_Lighting
    // - for each swapImage: bind in each uniform buffer at its appropriate index
    {
        DescriptorSets descriptorSetIndex = DescriptorSet_Lighting;
        DescriptorSetChain& descriptorSetChain = m_lightingDescriptorSetChain;

        descriptorSetChain.Init(vkLogicalDevice, m_descriptorSetLayout[descriptorSetIndex].Get(), m_descriptorPool[descriptorSetIndex].Get(), descriptorSetIndex, numSwapImages);

        for (size_t i = 0; i < numSwapImages; i++)
        {
            DescriptorSetChain::DescriptorWrites descriptorWrites(descriptorSetChain.m_descriptorSets[i]);
            m_lightingGlobalUniformChain.AddDescriptorWrite(descriptorWrites, LightingDescriptorSetBinding_LightingUniforms, i);

            descriptorSetChain.Write(vkLogicalDevice, descriptorWrites, m_descriptorSetLayout[Vulkan::DescriptorSet_Lighting]);
        }
    }

    // DescriptorSet_Skinning is mostly handled by VulkanBoneMatrices.h

    // DescriptorSet_Misc
    {
        DescriptorSets descriptorSetIndex = DescriptorSet_Misc;
        DescriptorSetChain& descriptorSetChain = m_miscDescriptorSetChain;

        descriptorSetChain.Init(vkLogicalDevice, m_descriptorSetLayout[descriptorSetIndex].Get(), m_descriptorPool[descriptorSetIndex].Get(), descriptorSetIndex, numSwapImages);

        // note: we do no descriptor writes, these will be done elsewhere
        // potentially we could initialise some defaults i suppose, which we'd 'clear' back to at the end of the frame
    }
}

void Vulkan::DoneDescriptorSets()
{
}

//
// all GraphicsPipelines need to have an associated PipelineLayout,
// this describes the descriptor layouts used by the pipeline.
// 
// for an easy life i'll just make one PipelineLayout with enough space to cover
// - some global data
// - some per-material data
// - some push constants
// and use it for everything
//

void Vulkan::InitGlobalPipelineLayout()
{
    m_globalPipelineLayout.Init(
        &m_logicalDevice,
        m_descriptorSetLayout, num_DescriptorSet,
        PushConstantsStageMask, sizeof(PushConstants));
}

void Vulkan::DoneGlobalPipelineLayout()
{
    m_globalPipelineLayout.Done(&m_logicalDevice);
}

//
// CommandBuffer (these reference a VkFrameBuffer, so we need multiple ones)
//

void Vulkan::InitCommandBuffers()
{
    m_swapChain.InitCommandBuffers(&m_logicalDevice, m_mainCommandPool);
}

void Vulkan::DoneCommandBuffers()
{
    m_swapChain.DoneCommandBuffers();
}

//
// Draw
//

void Vulkan::BeginFrame()
{
    VkResult result;

    // cpu/gpu sync
    m_swapChain.Sync();

    // safely cleanup resources
    DeferredDestroy::Tick(m_swapChain.GetNum());

    // get an image from the swap chain
    uint32_t imageIndex;
    result = m_swapChain.Acquire(imageIndex);

    if (result == VK_ERROR_OUT_OF_DATE_KHR)
    {
        RecreateSwapChain();
        return;
    }
    else
        assert(result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR);

    const SwapChain::SwapIndexData& swapIndexData = m_swapChain.GetSwapIndexData()[imageIndex];

    // save for Present()
    m_acquiredImageIndex = imageIndex;
    m_copyCommandBuffer = swapIndexData.m_copyCommandBuffer;
    m_currCommandBuffer = swapIndexData.m_renderCommandBuffer;

    BeginCopyCommandBuffer();
    BeginMainCommandBuffer();
}

void Vulkan::BeginCopyCommandBuffer()
{
    m_copyCommandBuffer->Begin(false);
    MarkerBegin("copy", m_copyCommandBuffer);

    PFB_BeginFrame();

    MatrixBeginFrame(m_copyCommandBuffer);
    m_vertGlobalUniformChain.BeginFrame(&m_logicalDevice);
    m_lightingGlobalUniformChain.BeginFrame(&m_logicalDevice);

#if 1 // testing: deliberately use first slot, to check other slots work
    PerViewConstantBuffer dummyMatrices;
    DeviceMultiLightData dummyLights;
    m_vertGlobalUniformChain.Update(&m_logicalDevice, m_copyCommandBuffer, dummyMatrices);
    m_lightingGlobalUniformChain.Update(&m_logicalDevice, m_copyCommandBuffer, dummyLights);
#endif
}

void Vulkan::BeginMainCommandBuffer()
{
    m_isRecording = true;
    m_currCommandBuffer->Begin(false);
    MarkerBegin("render");

    // client needs to start a pass, eg. with PassChain.Begin(device)
}

void Vulkan::EndCopyCommandBuffer()
{
    PFB_EndFrame();

    MatrixEndFrame(m_copyCommandBuffer);
    m_vertGlobalUniformChain.EndFrame(&m_logicalDevice, m_copyCommandBuffer, m_acquiredImageIndex);
    m_lightingGlobalUniformChain.EndFrame(&m_logicalDevice, m_copyCommandBuffer, m_acquiredImageIndex);

    MarkerEnd(m_copyCommandBuffer);
    m_copyCommandBuffer->End();
}

void Vulkan::EndMainCommandBuffer()
{
    MarkerEnd();
    m_currCommandBuffer->End();

    m_isRecording = false;
}

void Vulkan::Present(bool isQuitting)
{
    EndCopyCommandBuffer();
    EndMainCommandBuffer();

    if (isQuitting)
        return; // abort before the submit, it'll just fail anyway

    VkResult result = m_swapChain.Submit(m_acquiredImageIndex);

    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR || m_frameBufferResized)
    {
        m_frameBufferResized = false;
        RecreateSwapChain();
    }
    else
        assert(result == VK_SUCCESS);

    m_swapChain.NextFrame();

    m_currCommandBuffer = nullptr;
    m_copyCommandBuffer = nullptr;
}

//
// Matrix
//

void Vulkan::MatrixBeginFrame(CommandBuffer* commandBuffer)
{
    m_nextObjectIndex = 0;

    // we have a separate uniform buffer per swap image, so we can safely modify it
    m_mappedObjectData = (PerObjectData*)m_objectMatrixUniformChain.MapStagingBuffer(&m_logicalDevice, m_acquiredImageIndex);
}

void Vulkan::MatrixEndFrame(CommandBuffer* commandBuffer)
{
#if 1 // TODO: fix me. afaik: doesn't work because copies are at end of frame
    m_objectMatrixUniformChain.UnmapStagingBufferAndCopy(&m_logicalDevice, m_acquiredImageIndex, m_copyCommandBuffer, false);
#else
    m_objectMatrixUniformChain.UnmapStagingBufferAndCopy(&m_logicalDevice, m_acquiredImageIndex, m_tempCommandBuffer, true);
#endif

    m_mappedObjectData = nullptr;
}

//
//
//

void Vulkan::InitFunctionPointers()
{
    VkDevice vkDevice = GetVkDevice();

    m_markerBeginFunc = (PFN_vkCmdDebugMarkerBeginEXT)vkGetDeviceProcAddr(vkDevice, "vkCmdDebugMarkerBeginEXT");
    m_markerEndFunc = (PFN_vkCmdDebugMarkerEndEXT)vkGetDeviceProcAddr(vkDevice, "vkCmdDebugMarkerEndEXT");
}

//
// Debug Markers
//

void Vulkan::MarkerBegin(const char* text, CommandBuffer* commandBuffer)
{
    if (m_markerBeginFunc)
    {
        if (!commandBuffer)
            commandBuffer = m_currCommandBuffer;

        VkDebugMarkerMarkerInfoEXT markerInfo = {}; // conveniently initialises color to 0 'ignored'
        markerInfo.sType = VK_STRUCTURE_TYPE_DEBUG_MARKER_MARKER_INFO_EXT;
        markerInfo.pMarkerName = text;

        m_markerBeginFunc(commandBuffer->Get(), &markerInfo);
    }
}

void Vulkan::MarkerEnd(CommandBuffer* commandBuffer)
{
    if (m_markerEndFunc)
    {
        if (!commandBuffer)
            commandBuffer = m_currCommandBuffer;

        m_markerEndFunc(commandBuffer->Get());
    }
}

//
//
//

void Vulkan::SetObjectName(VkDebugReportObjectTypeEXT objectType, uint64_t object, const char* name)
{
    m_logicalDevice.SetObjectName(objectType, object, name);
}

//
//
//

void Vulkan::RecreateTexture(VulkanTexture* existingTexture, uint32_t newWidth, uint32_t newHeight)
{
    VulkanTexture* dummyTexture = nullptr;

    switch (existingTexture->GetType())
    {
    case Texture::DepthBuffer:
        dummyTexture = (VulkanTexture*)gVulkan.g_device->CreateDepthBuffer(ResourceName("dummy"), newWidth, newHeight);
        break;
    case Texture::RenderTarget:
        dummyTexture = (VulkanTexture*)gVulkan.g_device->CreateRenderTarget(ResourceName("dummy"), newWidth, newHeight, 1, existingTexture->GetDeviceRenderTargetFormat());
        break;
    default:
        assert(false);
    }

    existingTexture->Resize(newWidth, newHeight);
    existingTexture->CopyImagesFrom(dummyTexture);

    dummyTexture->InternalClear(&gVulkan.m_logicalDevice, false);
    TextureManager::Free(dummyTexture);
}

//
//
//

size_t Vulkan::GetBytesPerPixel(VkFormat format) const
{
    switch (format)
    {
    case VK_FORMAT_R8_UNORM:
        return 1;
    case VK_FORMAT_R8G8B8A8_UNORM:
    case VK_FORMAT_B8G8R8A8_UNORM:
        return 4;
    case VK_FORMAT_R32G32B32A32_SFLOAT:
        return 16;
    case VK_FORMAT_R16G16_UINT:
        return 4;
    default:
        assertm(false, "unrecognised format");
    }
    return -1;
}

//
// 
//

void Vulkan::CMD_BindDescriptorSetsToCurrentPipeline(const char* name, const uint32_t firstSetIndex, const DescriptorSetChain** chains, const size_t numChains, std::vector<uint32_t>& dynamicOffsets)
{
    int swapIndex = gVulkan.m_acquiredImageIndex;

    // check if everything has been set
    #ifdef VK_VALIDATE_BINDINGS
    if (gVulkan.m_currPipeline) // TODO: hack so we can SetGlobalStructuredBuffer() prior to a pipeline set
    {
        BindValidator validator(gVulkan.m_currPipeline);
        validator.ValidateDescriptorSets(name, chains, numChains);
    }
    #endif

    // create VkDescriptorSet[] from DescriptorSetChain*[]
    std::vector<VkDescriptorSet> vkDescriptorSets;
    vkDescriptorSets.resize(numChains);

    for (int i = 0; i < numChains; ++i)
        vkDescriptorSets[i] = chains[i]->m_descriptorSets[swapIndex];

    // bind (descriptor sets can be used with any pipeline with a compatible layout)
    gVulkan.m_currCommandBuffer->BindDescriptorSets(
        m_globalPipelineLayout.Get(),
        firstSetIndex,
        (uint32_t)vkDescriptorSets.size(),
        vkDescriptorSets.data(),
        dynamicOffsets);
}

void Vulkan::CMD_SetPushConstants(const PushConstants& pushConstants)
{
    gVulkan.m_currCommandBuffer->PushConstants(m_globalPipelineLayout.Get(), Vulkan::PushConstantsStageMask, (void*)&pushConstants, sizeof(pushConstants));
}

//
//
//

void Vulkan::PFB_Init()
{
    m_perFrame.resize(m_swapChain.GetNum());
    int i = 0;
    for (Buffer& buffer : m_perFrame)
    {
        buffer.InitStaging(&m_logicalDevice, PerFrameBufferSize);

        char name[256];
        sprintf_s(name, "perFrame%d", i++);
        buffer.SetDebugName(&m_logicalDevice, name);
    }
}

void Vulkan::PFB_Done()
{
    for (Buffer& buffer : m_perFrame)
        buffer.Done(&m_logicalDevice);
}

void Vulkan::PFB_BeginFrame()
{
    Buffer& buffer = m_perFrame[m_acquiredImageIndex];
    m_pfbStart = m_pfbWrite = (BYTE*)buffer.Map(&m_logicalDevice, 0, PerFrameBufferSize);
    m_pfbEnd = m_pfbStart + PerFrameBufferSize;
}

void* Vulkan::PFB_Alloc(const size_t dataSize)
{
    void* returnBuffer = m_pfbWrite;

    assert(m_pfbWrite + dataSize <= m_pfbEnd);

    m_pfbWrite += dataSize;

    return returnBuffer;
}

void Vulkan::PFB_CopyToBuffer(void* pfb, const size_t dataSize, Buffer& destBuffer)
{
    Buffer& buffer = m_perFrame[m_acquiredImageIndex];
    VkDeviceSize offset = static_cast<BYTE*>(pfb) - m_pfbStart;

    Buffer::CopyNoWait(m_copyCommandBuffer, &m_logicalDevice, buffer, offset, destBuffer, 0, dataSize);
}

void Vulkan::CMD_QueueFrameUploadTo(const BYTE* dataSrc, const size_t dataSize, Buffer& destBuffer)
{
    void* pfb = PFB_Alloc(dataSize);
    memcpy(pfb, dataSrc, dataSize);

    PFB_CopyToBuffer(pfb, dataSize, destBuffer);
}

void Vulkan::PFB_EndFrame()
{
    Buffer& buffer = m_perFrame[m_acquiredImageIndex];
    buffer.Unmap(&m_logicalDevice);
}
