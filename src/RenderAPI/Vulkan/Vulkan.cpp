#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "System/Log.h"

#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Core/Light/Light.h"
#include "RenderAPI/Core/DebugUtil/Locators.h"
#include "RenderAPI/Core/DebugUtil/Text.h"
#include "RenderAPI/Core/DebugUtil/Line.h"
#include "RenderAPI/Core/DebugUtil/Sphere.h"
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

#include "Renderer/Scene/Resources/Resources.h" // DEP_TODO: 
#include "System/FileSystem.h"

// temp: for PostProcessShader
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/Buffer/VertexLayout.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"

#pragma comment(lib, "vulkan-1.lib")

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

    // DescriptorSet_Skinning
    {
        DescriptorSetLayout::Bindings bindings;

        bindings.AddUniformBuffers(SkinningDescriptorSetBindings_BoneMatrices, 1, VK_SHADER_STAGE_VERTEX_BIT, false);

        m_descriptorSetLayout[DescriptorSet_Skinning].Init(&m_logicalDevice, bindings, "skinning");
    }

    // DescriptorSet_Material
    // the intention is that m_materialDescriptorSetLayout is compatible with all material types
    // so this holds the maximum amount of bindings we could ever need
    {
        DescriptorSetLayout::Bindings bindings;
        
        // TODO: surely we can add each of these in one call?
        for (size_t i = 0; i < MaxMaterialSamplers_Vert; ++i)
            bindings.AddSamplerLayouts(MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture + (int)i, 1, VK_SHADER_STAGE_VERTEX_BIT);

        for(size_t i = 0; i < MaxMaterialSamplers_Frag; ++i)
            bindings.AddSamplerLayouts(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + (int)i, 1, VK_SHADER_STAGE_FRAGMENT_BIT);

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

    m_vertGlobalUniformChain.Init(&m_logicalDevice, numSwapIndex, true, "VertGlobal");
    m_skinningNullUniformChain.Init(&m_logicalDevice, numSwapIndex, false, "SkinningNull");
    m_lightingGlobalUniformChain.Init(&m_logicalDevice, numSwapIndex, true, "LightingGlobal");

    static_assert(sizeof(PerObjectData) * MaxObjectsPerScene <= 65536, "exceeded UBO size, consider SSBO or adjust constants");
    m_objectMatrixUniformChain.Init(&m_logicalDevice, numSwapIndex, 1, sizeof(PerObjectData) * MaxObjectsPerScene, false, "PerObjectData");
}

void Vulkan::DoneUniformBuffers()
{
    m_vertGlobalUniformChain.Done(&m_logicalDevice);
    m_skinningNullUniformChain.Done(&m_logicalDevice);
    m_lightingGlobalUniformChain.Done(&m_logicalDevice);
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

    // DescriptorSet_Global
    {
        DescriptorPool::PoolSizes poolSizes(numSwapIndex);
        poolSizes.AddUniformBuffers(1, true);   // GlobalDescriptorSetBinding_VertGlobalUniforms
        poolSizes.AddUniformBuffers(1, false);  // GlobalDescriptorSetBinding_ObjectMatrixUniforms

        m_descriptorPool[DescriptorSet_Global].Init(GetVkDevice(), poolSizes, numSwapIndex * 1);
    }

    // DescriptorSet_Skinning
    {
        DescriptorPool::PoolSizes poolSizes(numSwapIndex);
        poolSizes.AddUniformBuffers(1, false);  // SkinningDescriptorSetBindings_BoneMatrices

        m_descriptorPool[DescriptorSet_Skinning].Init(GetVkDevice(), poolSizes, numSwapIndex * MaxSkinnedObjects);
    }

    // DescriptorSet_Material
    {
        DescriptorPool::PoolSizes poolSizes(numSwapIndex);
        poolSizes.AddUniformBuffers(MaxMaterials * MaxMaterialUniformBuffers_Total, false); // per material: MaxMaterialUniformBuffers_Total uniform buffers (*numSwapImage?)
        poolSizes.AddSamplerLayouts(MaxMaterials * MaxMaterialSamplers_Total);              // per material: MaxMaterialSamplers_Total samplers

        m_descriptorPool[DescriptorSet_Material].Init(GetVkDevice(), poolSizes, numSwapIndex * MaxMaterials);
    }

    // DescriptorSet_Lighting
    {
        DescriptorPool::PoolSizes poolSizes(numSwapIndex);
        poolSizes.AddUniformBuffers(1, true);    // LightingDescriptorSetBinding_LightingUniforms

        m_descriptorPool[DescriptorSet_Lighting].Init(GetVkDevice(), poolSizes, numSwapIndex * 1);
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

        descriptorSetChain.Init(vkLogicalDevice, m_descriptorSetLayout[descriptorSetIndex].Get(), m_descriptorPool[descriptorSetIndex].Get(), numSwapImages);

        for (size_t i = 0; i < numSwapImages; i++)
        {
            DescriptorSetChain::DescriptorWrites descriptorWrites(descriptorSetChain.m_descriptorSets[i]);
            m_vertGlobalUniformChain.AddDescriptorWrite(descriptorWrites, GlobalDescriptorSetBinding_VertGlobalUniforms, i);
            m_objectMatrixUniformChain.AddDescriptorWrite(descriptorWrites, GlobalDescriptorSetBinding_ObjectMatrixUniforms, i);

            descriptorSetChain.Write(vkLogicalDevice, descriptorWrites);
        }
    }

    // DescriptorSet_Skinning is mostly handled by VulkanBoneMatrices.h
    // but we create a default uniform chain, for non-skinned objects
    {
        DescriptorSets descriptorSetIndex = DescriptorSet_Skinning;
        DescriptorSetChain& descriptorSetChain = m_skinningNullDescriptorSetChain;

        descriptorSetChain.Init(vkLogicalDevice, m_descriptorSetLayout[descriptorSetIndex].Get(), m_descriptorPool[descriptorSetIndex].Get(), numSwapImages);

        for (size_t i = 0; i < numSwapImages; i++)
        {
            DescriptorSetChain::DescriptorWrites descriptorWrites(descriptorSetChain.m_descriptorSets[i]);
            m_skinningNullUniformChain.AddDescriptorWrite(descriptorWrites, SkinningDescriptorSetBindings_BoneMatrices, i);

            descriptorSetChain.Write(vkLogicalDevice, descriptorWrites);
        }
    }

    // DescriptorSet_Material is handled in VulkanMaterial.h

    // DescriptorSet_Lighting
    // - for each swapImage: bind in each uniform buffer at its appropriate index
    {
        DescriptorSets descriptorSetIndex = DescriptorSet_Lighting;
        DescriptorSetChain& descriptorSetChain = m_lightingDescriptorSetChain;

        descriptorSetChain.Init(vkLogicalDevice, m_descriptorSetLayout[descriptorSetIndex].Get(), m_descriptorPool[descriptorSetIndex].Get(), numSwapImages);

        for (size_t i = 0; i < numSwapImages; i++)
        {
            DescriptorSetChain::DescriptorWrites descriptorWrites(descriptorSetChain.m_descriptorSets[i]);
            m_lightingGlobalUniformChain.AddDescriptorWrite(descriptorWrites, LightingDescriptorSetBinding_LightingUniforms, i);

            descriptorSetChain.Write(vkLogicalDevice, descriptorWrites);
        }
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
    std::array<VkDescriptorSetLayout, num_DescriptorSet> setLayouts =
    {
        m_descriptorSetLayout[DescriptorSet_Global].Get(),
        m_descriptorSetLayout[DescriptorSet_Material].Get(),
        m_descriptorSetLayout[DescriptorSet_Lighting].Get(),
        m_descriptorSetLayout[DescriptorSet_Skinning].Get(),
    };
    for (int i = 0; i < num_DescriptorSet; ++i)
        assert(setLayouts[i]);

    VkPipelineLayoutCreateInfo pipelineLayoutInfo = {};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = (uint32_t)setLayouts.size();
    pipelineLayoutInfo.pSetLayouts = setLayouts.data();

    // pushConstants: these are reset per pass and seem to be for high-frequency (eg. per model) change data
    // we get a guaranteed minimum 128 bytes (so i'd thought fade, but possibly model matrix too)
    std::array<VkPushConstantRange, 1> ranges =
    {
        {
            PushConstantsStageMask,
            0,
            sizeof(PushConstants)
        }
    };
    pipelineLayoutInfo.pushConstantRangeCount = (uint32_t)ranges.size();
    pipelineLayoutInfo.pPushConstantRanges = ranges.data();

    VkResult result = vkCreatePipelineLayout(GetVkDevice(), &pipelineLayoutInfo, nullptr, &m_globalPipelineLayout);
    assert(result == VK_SUCCESS);
}

void Vulkan::DoneGlobalPipelineLayout()
{
    vkDestroyPipelineLayout(GetVkDevice(), m_globalPipelineLayout, nullptr);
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
        dummyTexture = (VulkanTexture*)gVulkan.g_device->CreateRenderTarget(ResourceName("dummy"), newWidth, newHeight, existingTexture->GetDeviceRenderTargetFormat());
        break;
    default:
        assert(false);
    }

    existingTexture->Resize(newWidth, newHeight);
    existingTexture->CopyImagesFrom(dummyTexture);

    dummyTexture->InternalClear(&gVulkan.m_logicalDevice, false);
    TextureManager::Free(dummyTexture);
}
