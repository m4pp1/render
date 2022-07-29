#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "System/Log.h"
#include "System/Timer.h"
#include "System/FileSystem.h"

#include "RenderAPI/Core/Manager/TextureManager.h"

#include "RenderAPI/Vulkan/Abstractions/VulkanCommon.h"
#include "RenderAPI/Vulkan/Abstractions/DeferredDestroy.h"
#include "RenderAPI/Vulkan/Abstractions/CommandPool.h"
#include "RenderAPI/Vulkan/Abstractions/CommandBuffer.h"
#include "RenderAPI/Vulkan/Abstractions/Image.h"
#include "RenderAPI/Vulkan/Abstractions/ObjectRegistry.h"
#include "RenderAPI/Vulkan/Abstractions/VulkanDebug.h"
#include "RenderAPI/Vulkan/Derived/VulkanRenderPass.h"
#include "RenderAPI/Vulkan/Derived/VulkanPipelineState.h"
#include "RenderAPI/Vulkan/Derived/VulkanMaterial.h"
#include "RenderAPI/Vulkan/Derived/VulkanTexture.h"
#include "RenderAPI/Vulkan/Util/VulkanBindValidator.h"
#include "RenderAPI/Vulkan/Util/DescriptorPoolManager/Manager.h"
#include "RenderAPI/DeviceTimer.h"

#pragma comment(lib, "vulkan-1.lib")

// rather than setting a full ObjectRenderData and setting global lights
// we just set push constants containing the data for this light (currently only used in StencilLighting)
//#define VULKAN_USE_SINGLE_LIGHT_PUSH_CONSTANTS

//#define DEBUG_LOG_PASS_TIMINGS

#if VK_HEADER_VERSION > 126
    #define ENABLE_QUERY_POOL // disable for sdk < 1.1.130.0
#endif

const size_t PerFrameBufferSize = 1 * 1024 * 1024;

Vulkan gVulkan;

void Vulkan::Init(WindowSurface::TSetupParam setupParam, const LogicalDevice::SRGBFlags srgbFlags)
{
    m_setupParam = setupParam;
    m_supportsSingleLightPushConstants = false;
    m_isRecording = false;
    m_attached = false;

    m_windowSurface.Init(&m_instance, setupParam);

    m_foundPhysicalDevice = PhysicalDevice::Find(m_instance.Get(), m_windowSurface.Get());
    vkGetPhysicalDeviceProperties(m_foundPhysicalDevice, &m_physicalDeviceProperties);
    m_logicalDevice.Init(gVulkan.m_foundPhysicalDevice, &m_windowSurface, srgbFlags, m_instance.ValidationLayersEnabled());
    DeferredDestroy::Init(&m_logicalDevice, m_foundPhysicalDevice);

    InitQueryPool();

    m_swapChain.Init(m_foundPhysicalDevice, &m_logicalDevice, &m_windowSurface);

    m_mainCommandPool = new CommandPool(&m_logicalDevice, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT);
    m_tempCommandPool = new CommandPool(&m_logicalDevice, VK_COMMAND_POOL_CREATE_TRANSIENT_BIT | VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT);
    m_tempCommandBuffer = new CommandBuffer(m_logicalDevice.GetDevice(), m_tempCommandPool->Get());

    InitDescriptorSetLayout();
    InitGlobalPipelineLayout();

    m_swapChain.InitSwapChain(&m_logicalDevice);

    InitUniformBuffers();
    InitDescriptorPool();
    InitDescriptorSets();
    InitCommandBuffers();
    m_perFrameBuffer.Init(&m_logicalDevice, m_swapChain.GetNum(), PerFrameBufferSize);

    InitDefaultRenderPassSetup();

    m_currRenderPass = nullptr;
}

void Vulkan::PostInit()
{
}

void Vulkan::Wait()
{
    vkDeviceWaitIdle(gVulkan.m_logicalDevice.GetDevice());
}

void Vulkan::EarlyDone()
{
    // this holds a Texture, we want to remove it before we free TextureManager
    DoneDefaultRenderPassSetup();
}

void Vulkan::Done()
{
    assert(!m_attached);
    m_swapChain.DoneSwapChain();

    DoneGlobalPipelineLayout();
    DoneDescriptorSetLayout();
    DoneDescriptorSets();
    DoneDescriptorPool();
    DoneUniformBuffers();
    m_perFrameBuffer.Done();
    delete m_tempCommandBuffer;
    delete m_tempCommandPool;
    delete m_mainCommandPool;

    DoneQueryPool();

    m_swapChain.Done();

    DeferredDestroy::Done();

    m_logicalDevice.Done();

    m_windowSurface.Done();
    
    // strictly at this point the only objects in the ObjectRegistry /should/ be
    // - VK_OBJECT_TYPE_UNKNOWN: DebugUtilsMessengerEXT
    // - VK_OBJECT_TYPE_PHYSICAL_DEVICE: which is created on demand
    // in reality we also have
    // - all the swap chain images: the returned VK_OBJECT_TYPE_IMAGE handle
    //   doesn't match either of the ints we got in their create message
    // we can't clear it's array though, or we'll fail when Instance is destroyed
    // (it's a member of the global gVulkan)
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

    // note: Detach() and Attach() calls need to be made on the Device in this case
    // this ensures 'DeviceAttachable's get their Detach() call.
    // this is particularly important for PassChain, which creates FrameBuffers which reference the 'VkImage's from the swap chain.
    // it will call our Vulkan::Detach()/Attach() afterwards
    Device* device = Device::Get();

    DoneCommandBuffers();
    vkDeviceWaitIdle(GetVkDevice());
    DoneDefaultRenderPassSetup(); // gVulkan.m_defaultRenderPass is referenced in VulkanPipelineState::Create()
    device->Detach();

    InitDefaultRenderPassSetup();
    device->Attach();
    InitCommandBuffers();
}

void Vulkan::Attach()
{
    m_swapChain.InitSwapChain(&m_logicalDevice); // on first call, we will have already done this, so it's a reattach too

    // TODO: really this should be in platform neutral code
    g_device->m_width = m_swapChain.GetExtent().width;
    g_device->m_height = m_swapChain.GetExtent().height;

    // whenever swapchain is created, we need to rebuild the pre-rotate transform
    VkSurfaceTransformFlagBitsKHR transform = m_swapChain.GetTransform();
    float degrees = 0;
    switch(transform)
    {
#if 0
    case VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR:    degrees = 90.0f;    break;
    case VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR:   degrees = 270.0f;   break;
#else // no idea why this seems to be necessary (related to #ROTATE_FIX ?)
    case VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR:    degrees = 270.0f;    break;
    case VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR:   degrees =  90.0f;   break;
#endif
    case VK_SURFACE_TRANSFORM_ROTATE_180_BIT_KHR:   degrees = 180.0f;   break;
    default: break;
    }
    glm::matrix mat = glm::rotate(glm::identity_matrix(), glm::radians(degrees), glm::vec3(0, 0, 1));
    Log("rotation: %f degrees, %d x %d\n", degrees, g_device->GetWidth(), g_device->GetHeight());
    g_device->SetPreRotateMatrix(mat);

    //
    m_passTimings.clear();

    m_attached = true;
}

void Vulkan::Detach()
{
    vkDeviceWaitIdle(gVulkan.GetVkDevice()); // TODO: i think this should call the Queue function?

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
#ifdef VULKAN_USE_DESCRIPTOR_POOL_MANAGER
    m_descriptorPoolManager = new DescriptorPoolManager;
    m_descriptorPoolManager->Init();
#endif

    // DescriptorSet_View
    {
        DescriptorSetLayout::Bindings bindings;

        bindings.AddUniformBuffers(ViewDescriptorSetBinding_GlobalUniforms,   1, VkShaderStageFlagBits(VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT), true);

        #ifdef VULKAN_USE_DESCRIPTOR_POOL_MANAGER
        m_descriptorSetLayout[DescriptorSet_View] = m_descriptorPoolManager->CreateLayout(bindings, ResourceName("view"));
        #else
        m_descriptorSetLayout[DescriptorSet_View].Init(&m_logicalDevice, bindings, "view");
        #endif
    }

    // DescriptorSet_Material
    #ifdef FLEXIBLE_MATERIAL_DESCRIPTOR_SET_LAYOUT
    #else
    // the intention is that m_materialDescriptorSetLayout is compatible with all material types
    // so this holds the maximum amount of bindings we could ever need
    // TODO: this isn't very flexible really is it ;P
    #endif
    {
        DescriptorSetLayout::Bindings bindings;
        
        #if defined(FLEXIBLE_MATERIAL_DESCRIPTOR_SET_LAYOUT) && !defined(FALLBACK_USE_LEGACY_LAYOUT)
        // use a dummy set of bindings. m_descriptorSetLayout[i] can't be null and we need some entry or the pool sizes array is empty
        bindings.AddUniformBuffers(242, 1, VK_SHADER_STAGE_VERTEX_BIT, false);
        #else

        #ifdef FALLBACK_USE_LEGACY_LAYOUT
        static const int MaxMaterialUniformBuffers_Vert = 6;
        static const int MaxMaterialUniformBuffers_Frag = 6;
        static const int MaxMaterialUniformBuffers_Total = MaxMaterialUniformBuffers_Vert + MaxMaterialUniformBuffers_Frag;

        static const int MaxMaterialCombinedImageSamplers_Vert = 8;
        static const int MaxMaterialCombinedImageSamplers_Frag = 12;
        static const int MaxMaterialCombinedImageSamplers_Total = MaxMaterialCombinedImageSamplers_Vert + MaxMaterialCombinedImageSamplers_Frag;

        static const int MaxMaterialStorageBuffers_Vert = 2;
        static const int MaxMaterialStorageBuffers_Frag = 2;
        static const int MaxMaterialStorageBuffers_Total = MaxMaterialStorageBuffers_Vert + MaxMaterialStorageBuffers_Frag;

        static const int MaxMaterialSamplers_Vert = 6;
        static const int MaxMaterialSamplers_Frag = 6;
        static const int MaxMaterialSamplers_Total = MaxMaterialSamplers_Vert + MaxMaterialSamplers_Frag;

        enum MaterialDescriptorSetBindings
        {
            // although it's weird to have the uniforms at the end (complicating renumbering), it does mean that fragment slots line up with GenericMaterialSlotID
            MaterialDescriptorSetBinding_FirstVertMaterialUniformBuffer,
            MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer = MaterialDescriptorSetBinding_FirstVertMaterialUniformBuffer + MaxMaterialUniformBuffers_Vert,
            MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture = MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + MaxMaterialUniformBuffers_Frag,
            MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture = MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture + MaxMaterialCombinedImageSamplers_Vert,
            MaterialDescriptorSetBinding_FirstVertMaterialStorageBuffer = MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + MaxMaterialCombinedImageSamplers_Frag,
            MaterialDescriptorSetBinding_FirstFragMaterialStorageBuffer = MaterialDescriptorSetBinding_FirstVertMaterialStorageBuffer + MaxMaterialStorageBuffers_Vert,
            MaterialDescriptorSetBinding_FirstVertMaterialSampler = MaterialDescriptorSetBinding_FirstFragMaterialStorageBuffer + MaxMaterialStorageBuffers_Frag,
            MaterialDescriptorSetBinding_FirstFragMaterialSampler = MaterialDescriptorSetBinding_FirstVertMaterialSampler + MaxMaterialSamplers_Vert,
        };
        #endif

        for (size_t i = 0; i < MaxMaterialCombinedImageSamplers_Vert; ++i)
            bindings.AddCombinedImageSamplerLayouts(MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture   + (int)i, 1, VK_SHADER_STAGE_VERTEX_BIT);

        for(size_t i = 0; i < MaxMaterialCombinedImageSamplers_Frag; ++i)
            bindings.AddCombinedImageSamplerLayouts(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture   + (int)i, 1, VK_SHADER_STAGE_FRAGMENT_BIT);

        for (size_t i = 0; i < MaxMaterialUniformBuffers_Vert; ++i)
            bindings.AddUniformBuffers(MaterialDescriptorSetBinding_FirstVertMaterialUniformBuffer + (int)i, 1, VK_SHADER_STAGE_VERTEX_BIT, false);

        for (size_t i = 0; i < MaxMaterialUniformBuffers_Frag; ++i)
            bindings.AddUniformBuffers(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + (int)i, 1, VK_SHADER_STAGE_FRAGMENT_BIT, false);

        for (size_t i = 0; i < MaxMaterialStorageBuffers_Vert; ++i)
            bindings.AddStorageBuffers(MaterialDescriptorSetBinding_FirstVertMaterialStorageBuffer + (int)i, 1, VK_SHADER_STAGE_VERTEX_BIT, false);

        for (size_t i = 0; i < MaxMaterialStorageBuffers_Frag; ++i)
            bindings.AddStorageBuffers(MaterialDescriptorSetBinding_FirstFragMaterialStorageBuffer + (int)i, 1, VK_SHADER_STAGE_FRAGMENT_BIT, false);

        for (size_t i = 0; i < MaxMaterialSamplers_Vert; ++i)
            bindings.AddSampler(MaterialDescriptorSetBinding_FirstVertMaterialSampler + (int)i, 1, VK_SHADER_STAGE_VERTEX_BIT);

        for (size_t i = 0; i < MaxMaterialSamplers_Frag; ++i)
            bindings.AddSampler(MaterialDescriptorSetBinding_FirstFragMaterialSampler + (int)i, 1, VK_SHADER_STAGE_FRAGMENT_BIT);
        #endif

        #ifdef VULKAN_USE_DESCRIPTOR_POOL_MANAGER
        m_descriptorSetLayout[DescriptorSet_Material] = m_descriptorPoolManager->CreateLayout(bindings, ResourceName("static material"), &m_staticMaterialDescriptorSetLayoutHash);
        #else
        m_descriptorSetLayout[DescriptorSet_Material].Init(&m_logicalDevice, bindings, "material");
        #endif
    }

    // DescriptorSet_Lighting
    {
        DescriptorSetLayout::Bindings bindings;

        bindings.AddUniformBuffers(LightingDescriptorSetBinding_LightingUniforms, 1, VK_SHADER_STAGE_FRAGMENT_BIT, true);
        bindings.AddStorageBuffers(LightingDescriptorSetBinding_TiledLightIndices, 1, VK_SHADER_STAGE_FRAGMENT_BIT, false);
        bindings.AddStorageBuffers(LightingDescriptorSetBinding_TiledLights, 1, VK_SHADER_STAGE_FRAGMENT_BIT, false);

        #ifdef VULKAN_USE_DESCRIPTOR_POOL_MANAGER
        m_descriptorSetLayout[DescriptorSet_Lighting] = m_descriptorPoolManager->CreateLayout(bindings, ResourceName("lighting"));
        #else
        m_descriptorSetLayout[DescriptorSet_Lighting].Init(&m_logicalDevice, bindings, "lighting");
        #endif
    }

#ifdef ENABLE_SKINNING
    // DescriptorSet_Skinning
    {
        DescriptorSetLayout::Bindings bindings;

        bindings.AddStorageBuffers(SkinningDescriptorSetBindings_BoneMatrices, 1, VK_SHADER_STAGE_VERTEX_BIT, false);

        #ifdef VULKAN_USE_DESCRIPTOR_POOL_MANAGER
        m_descriptorSetLayout[DescriptorSet_Skinning] = m_descriptorPoolManager->CreateLayout(bindings, ResourceName("skinning"));
        #else
        m_descriptorSetLayout[DescriptorSet_Skinning].Init(&m_logicalDevice, bindings, "skinning");
        #endif
    }
#endif

    // DescriptorSet_Object
    {
        DescriptorSetLayout::Bindings bindings;

        bindings.AddUniformBuffers(ObjectDescriptorSetBinding_ObjectMatrixUniforms, 1, VK_SHADER_STAGE_VERTEX_BIT, true);

        #ifdef VULKAN_USE_DESCRIPTOR_POOL_MANAGER
        m_descriptorSetLayout[DescriptorSet_Object] = m_descriptorPoolManager->CreateLayout(bindings, ResourceName("object"));
        #else
        m_descriptorSetLayout[DescriptorSet_Object].Init(&m_logicalDevice, bindings, "object");
        #endif
    }
}

void Vulkan::DoneDescriptorSetLayout()
{
#ifdef VULKAN_USE_DESCRIPTOR_POOL_MANAGER
#else
    for(size_t i = 0; i < num_DescriptorSet; ++i)
        m_descriptorSetLayout[i].Done(GetVkDevice());
#endif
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
    int numLightingSlots = MaxViews;

#ifdef VULKAN_USE_SINGLE_LIGHT_PUSH_CONSTANTS
    m_supportsSingleLightPushConstants = true;
#else
    numLightingSlots *= 64; // roughly MaxLights (we need some for the set and restore)
#endif

    m_vertGlobalUniformChain.Init(&m_logicalDevice, MaxViews, numSwapIndex, true, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, "VertGlobal");
    m_lightingGlobalUniformChain.Init(&m_logicalDevice, numLightingSlots, numSwapIndex, true, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, "LightingGlobal");
    m_skinningNullUniformChain.Init(&m_logicalDevice, MaxViews, numSwapIndex, false, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, "SkinningNull");
    m_objectMatrixUniformChain.Init(&m_logicalDevice, MaxObjectsPerScene, numSwapIndex, true, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, "PerObjectData"); // TODO: surely this needs *MaxViews?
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
//

void Vulkan::InitDescriptorPool()
{
    int numSwapIndex = (int)m_swapChain.GetNum();

#ifdef VULKAN_USE_DESCRIPTOR_POOL_MANAGER
#else
    m_descriptorPoolManager.Init();
#endif

#ifdef VULKAN_USE_DESCRIPTOR_POOL_MANAGER
    m_descriptorPool[DescriptorSet_View    ] = m_descriptorPoolManager->FindOrCreatePool(m_descriptorSetLayout[DescriptorSet_View    ], numSwapIndex * 1);
    m_descriptorPool[DescriptorSet_Material] = m_descriptorPoolManager->FindOrCreatePool(m_descriptorSetLayout[DescriptorSet_Material], numSwapIndex * MaxMaterials);
    m_descriptorPool[DescriptorSet_Lighting] = m_descriptorPoolManager->FindOrCreatePool(m_descriptorSetLayout[DescriptorSet_Lighting], numSwapIndex * 1);
    #ifdef ENABLE_SKINNING
    m_descriptorPool[DescriptorSet_Skinning] = m_descriptorPoolManager->FindOrCreatePool(m_descriptorSetLayout[DescriptorSet_Skinning], numSwapIndex * MaxSkinnedObjects);
    #endif
    m_descriptorPool[DescriptorSet_Object  ] = m_descriptorPoolManager->FindOrCreatePool(m_descriptorSetLayout[DescriptorSet_Object  ], numSwapIndex * 1);
#else
    {
        DescriptorSets descriptorSet = DescriptorSet_View;
        DescriptorPool::PoolSizes poolSizes;
        poolSizes.AddUniformBuffers(1, true);   // ViewDescriptorSetBinding_GlobalUniforms

        m_descriptorPool[descriptorSet].Init(GetVkDevice(), poolSizes, (int)numSwapIndex, 1, gVulkan.m_descriptorSetLayout[descriptorSet]);
    }

    {
        DescriptorSets descriptorSet = DescriptorSet_Material;
        DescriptorPool::PoolSizes poolSizes;
        poolSizes.AddUniformBuffers(MaxMaterialUniformBuffers_Total, false);                // per material: MaxMaterialUniformBuffers_Total uniform buffers
        poolSizes.AddCombinedImageSamplerLayouts(MaxMaterialCombinedImageSamplers_Total);   // per material: MaxMaterialCombinedImageSamplers_Total combined imagesamplers
        poolSizes.AddStorageBuffers(MaxMaterialStorageBuffers_Total, false);                // per material: MaxMaterialStorageBuffers_Total storage buffers
        poolSizes.AddSamplers(MaxMaterialSamplers_Total);                                   // per material: MaxMaterialSamplers_Total samplers

        m_descriptorPool[descriptorSet].Init(GetVkDevice(), poolSizes, (int)numSwapIndex, MaxMaterials, gVulkan.m_descriptorSetLayout[descriptorSet]);
    }

    {
        DescriptorSets descriptorSet = DescriptorSet_Lighting;
        DescriptorPool::PoolSizes poolSizes;
        poolSizes.AddUniformBuffers(1, true);   // LightingDescriptorSetBinding_LightingUniforms
        poolSizes.AddStorageBuffers(1, false);  // LightingDescriptorSetBindings_DeferredLightIndex
        poolSizes.AddStorageBuffers(1, false);  // LightingDescriptorSetBindings_DeferredLights

        m_descriptorPool[descriptorSet].Init(GetVkDevice(), poolSizes, (int)numSwapIndex, 1, gVulkan.m_descriptorSetLayout[descriptorSet]);
    }

#ifdef ENABLE_SKINNING
    {
        DescriptorSets descriptorSet = DescriptorSet_Skinning;
        DescriptorPool::PoolSizes poolSizes;
        poolSizes.AddStorageBuffers(1, false);  // SkinningDescriptorSetBindings_BoneMatrices

        m_descriptorPool[descriptorSet].Init(GetVkDevice(), poolSizes, (int)numSwapIndex, MaxSkinnedObjects, gVulkan.m_descriptorSetLayout[descriptorSet]);
    }
#endif

    {
        DescriptorSets descriptorSet = DescriptorSet_Object;
        DescriptorPool::PoolSizes poolSizes;
        poolSizes.AddUniformBuffers(1, true);   // ObjectDescriptorSetBinding_ObjectMatrixUniforms

        m_descriptorPool[descriptorSet].Init(GetVkDevice(), poolSizes, (int)numSwapIndex, 1, gVulkan.m_descriptorSetLayout[descriptorSet]);
    }
#endif
}

void Vulkan::DoneDescriptorPool()
{
#ifdef VULKAN_USE_DESCRIPTOR_POOL_MANAGER
#else
    for (size_t i = 0; i < num_DescriptorSet; ++i)
        m_descriptorPool[i].Done(GetVkDevice());
#endif

    m_descriptorPoolManager->Done();
    delete m_descriptorPoolManager;
    m_descriptorPoolManager = nullptr;
}

//
// DescriptorSets (nb. freed with descriptor pool)
// these are all the 'uniform + texture' inputs to a GraphicsPipeline
//

void Vulkan::InitDescriptorSets()
{
    VkDevice vkLogicalDevice = GetVkDevice();
    size_t numSwapImages = m_swapChain.GetNum();

    // DescriptorSet_View
    // - for each swapImage: bind in each uniform buffer at its appropriate index
    {
        DescriptorSets descriptorSetIndex = DescriptorSet_View;
        DescriptorSetChain& descriptorSetChain = m_viewDescriptorSetChain;

        #ifdef VULKAN_USE_DESCRIPTOR_POOL_MANAGER
        m_descriptorPoolManager->InitDescriptorSetChainFromGlobalPool(descriptorSetChain, descriptorSetIndex, "View", false);

        DescriptorSetChain::ChainWrites chainWrites(descriptorSetChain);
        m_vertGlobalUniformChain.ChainWriteUniformBuffer(chainWrites, ViewDescriptorSetBinding_GlobalUniforms);
        chainWrites.Write(vkLogicalDevice, *m_descriptorSetLayout[descriptorSetIndex]);
        #else
        descriptorSetChain.Init(&m_logicalDevice, m_descriptorSetLayout[descriptorSetIndex].Get(), m_descriptorPool[descriptorSetIndex].Get(), descriptorSetIndex, numSwapImages, "View");

        for (size_t i = 0; i < numSwapImages; i++)
        {
            DescriptorSetChain::DescriptorWrites descriptorWrites(descriptorSetChain.m_descriptorSets[i]);
            m_vertGlobalUniformChain.AddUniformBufferDescriptorWrite(descriptorWrites, ViewDescriptorSetBinding_GlobalUniforms, i);

            #ifdef VULKAN_USE_DESCRIPTOR_POOL_MANAGER
            descriptorSetChain.Write(vkLogicalDevice, descriptorWrites, *m_descriptorSetLayout[Vulkan::DescriptorSet_View]);
            #else
            descriptorSetChain.Write(vkLogicalDevice, descriptorWrites, m_descriptorSetLayout[Vulkan::DescriptorSet_View]);
            #endif
        }
        #endif
    }

    // DescriptorSet_Material is handled in VulkanMaterial.h

    // DescriptorSet_Lighting
    // - for each swapImage: bind in each uniform buffer at its appropriate index
    {
        DescriptorSets descriptorSetIndex = DescriptorSet_Lighting;
        DescriptorSetChain& descriptorSetChain = m_lightingDescriptorSetChain;

        #ifdef VULKAN_USE_DESCRIPTOR_POOL_MANAGER
        m_descriptorPoolManager->InitDescriptorSetChainFromGlobalPool(descriptorSetChain, descriptorSetIndex, "Lighting", false);

        DescriptorSetChain::ChainWrites chainWrites(descriptorSetChain);
        m_lightingGlobalUniformChain.ChainWriteUniformBuffer(chainWrites, LightingDescriptorSetBinding_LightingUniforms);
        chainWrites.Write(vkLogicalDevice, *m_descriptorSetLayout[descriptorSetIndex]);
        #else
        descriptorSetChain.Init(&m_logicalDevice, m_descriptorSetLayout[descriptorSetIndex].Get(), m_descriptorPool[descriptorSetIndex].Get(), descriptorSetIndex, numSwapImages, "Lighting");

        for (size_t i = 0; i < numSwapImages; i++)
        {
            DescriptorSetChain::DescriptorWrites descriptorWrites(descriptorSetChain.m_descriptorSets[i]);
            m_lightingGlobalUniformChain.AddUniformBufferDescriptorWrite(descriptorWrites, LightingDescriptorSetBinding_LightingUniforms, i);

            #ifdef VULKAN_USE_DESCRIPTOR_POOL_MANAGER
            descriptorSetChain.Write(vkLogicalDevice, descriptorWrites, *m_descriptorSetLayout[Vulkan::DescriptorSet_Lighting]);
            #else
            descriptorSetChain.Write(vkLogicalDevice, descriptorWrites, m_descriptorSetLayout[Vulkan::DescriptorSet_Lighting]);
            #endif
        }
        #endif
    }

    // DescriptorSet_Skinning is mostly handled by VulkanStructuredBuffer

    // DescriptorSet_Object
    {
        DescriptorSets descriptorSetIndex = DescriptorSet_Object;
        DescriptorSetChain& descriptorSetChain = m_objectDescriptorSetChain;

        #ifdef VULKAN_USE_DESCRIPTOR_POOL_MANAGER
        m_descriptorPoolManager->InitDescriptorSetChainFromGlobalPool(descriptorSetChain, descriptorSetIndex, "Object", false);

        DescriptorSetChain::ChainWrites chainWrites(descriptorSetChain);
        m_objectMatrixUniformChain.ChainWriteUniformBuffer(chainWrites, ObjectDescriptorSetBinding_ObjectMatrixUniforms);
        chainWrites.Write(vkLogicalDevice, *m_descriptorSetLayout[descriptorSetIndex]);
        #else
        descriptorSetChain.Init(&m_logicalDevice, m_descriptorSetLayout[descriptorSetIndex].Get(), m_descriptorPool[descriptorSetIndex].Get(), descriptorSetIndex, numSwapImages, "object");

        for (size_t i = 0; i < numSwapImages; i++)
        {
            DescriptorSetChain::DescriptorWrites descriptorWrites(descriptorSetChain.m_descriptorSets[i]);
            m_objectMatrixUniformChain.AddUniformBufferDescriptorWrite(descriptorWrites, ObjectDescriptorSetBinding_ObjectMatrixUniforms, i);

            #ifdef VULKAN_USE_DESCRIPTOR_POOL_MANAGER
            descriptorSetChain.Write(vkLogicalDevice, descriptorWrites, *m_descriptorSetLayout[Vulkan::DescriptorSet_Object]);
            #else
            descriptorSetChain.Write(vkLogicalDevice, descriptorWrites, m_descriptorSetLayout[Vulkan::DescriptorSet_Object]);
            #endif
        }
        #endif
    }
}

void Vulkan::DoneDescriptorSets()
{
    #ifdef VULKAN_USE_DESCRIPTOR_POOL_MANAGER
    // works without this, but for the sake of clarity...
    m_descriptorPoolManager->DoneDesciptorSetChain(m_viewDescriptorSetChain, m_descriptorPool[DescriptorSet_View], false);
    m_descriptorPoolManager->DoneDesciptorSetChain(m_lightingDescriptorSetChain, m_descriptorPool[DescriptorSet_Lighting], false);
    // Materials should already have been cleaned up by this point
    // Skinning should be too - see comment in InitDescriptorSets()
    m_descriptorPoolManager->DoneDesciptorSetChain(m_objectDescriptorSetChain, m_descriptorPool[DescriptorSet_Object], false);
    #endif

    // clunky call to make sure any DescriptorSet deletes are processed before we destroy the pools which own them
    FlushDeferredDestroy();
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
#ifdef VULKAN_USE_DESCRIPTOR_POOL_MANAGER
    m_globalPipelineLayout.Init(
        &m_logicalDevice,
        (const DescriptorSetLayout**)m_descriptorSetLayout, num_DescriptorSet,
        PushConstantsStageMask, sizeof(PushConstants));
#else
    const DescriptorSetLayout* dsl[num_DescriptorSet];
    for (int i = 0; i < num_DescriptorSet; ++i)
        dsl[i] = &m_descriptorSetLayout[i];

    m_globalPipelineLayout.Init(
        &m_logicalDevice,
        dsl, num_DescriptorSet,
        PushConstantsStageMask, sizeof(PushConstants));
#endif
}

void Vulkan::DoneGlobalPipelineLayout()
{
    m_globalPipelineLayout.Done(&m_logicalDevice);
}

//
//
//

void Vulkan::InitDefaultRenderPassSetup()
{
    m_dummyOutputTexture = (VulkanTexture*)g_device->CreateRenderTarget(ResourceName("DummyRT"), 64, 64, 1, DeviceRenderTargetFormat::DeviceRenderTargetFormat_ARGB_Float);

    for (int i = 0; i <= MaxOutputsPerDefaultRenderPass; ++i)
    {
        RenderPassSetup renderPassSetup;
        char renderPassSetupName[256];
        sprintf(renderPassSetupName, "DummyRP-%doutputs", (int)i);
        renderPassSetup.m_name = renderPassSetupName;

        for (int o = 0; o < std::max(1, i); ++o)
        {
            RenderPassSetup::Output output;
            output.m_name = "DummyOutput";
            output.m_needLayout = TextureLayout_Write;
            output.m_nextLayout = TextureLayout_Write;
            output.m_texture = m_dummyOutputTexture;
            output.m_viewData.m_mipIndex = 0;
            output.m_viewData.m_layerIndex = 0;
            output.m_loadOp = RenderPassSetup::LoadOp_Clear;
            output.m_isPresent = false;
            renderPassSetup.m_outputs.push_back(output);
        }

        m_defaultRenderPass[i] = (VulkanRenderPass*)g_device->CreateRenderPass(ResourceName(renderPassSetupName), renderPassSetup); // TODO: bit weird to specify the name when it's part of the setup already
    }
}

void Vulkan::DoneDefaultRenderPassSetup()
{
    for (size_t i = 0; i <= MaxOutputsPerDefaultRenderPass; ++i)
        delete m_defaultRenderPass[i];

    TextureManager::Free(m_dummyOutputTexture);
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
    Timer acquireTimer;
    result = m_swapChain.Acquire(imageIndex);
    float acquireTime = acquireTimer.Update();
    FrameStatsHelper::Get().SetAcquireTime(acquireTime);

    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_ERROR_DEVICE_LOST)
        RecreateSwapChain();
    else
        assert(result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR);

    const SwapChain::SwapIndexData& swapIndexData = m_swapChain.GetSwapIndexData()[imageIndex];

    // save for Present()
    m_acquiredImageIndex = imageIndex;
    m_copyCommandBuffer = swapIndexData.m_copyCommandBuffer;
    m_currCommandBuffer = swapIndexData.m_renderCommandBuffer;

    BeginCopyCommandBuffer();
    BeginMainCommandBuffer();

    m_lastState.Reset();
}

void Vulkan::BeginCopyCommandBuffer()
{
    m_copyCommandBuffer->Begin(false);
    MarkerBegin("copy", m_copyCommandBuffer);

    m_perFrameBuffer.BeginFrame(m_acquiredImageIndex, m_copyCommandBuffer);

    MatrixBeginFrame(m_copyCommandBuffer);
    m_vertGlobalUniformChain.BeginFrame(m_perFrameBuffer, gVulkan.m_acquiredImageIndex);
    m_lightingGlobalUniformChain.BeginFrame(m_perFrameBuffer, gVulkan.m_acquiredImageIndex);

#if 1 // testing: deliberately use first slot, to check other slots work
    PerViewConstantBuffer dummyMatrices;
    DeviceMultiLightData dummyLights;
    m_vertGlobalUniformChain.Update(&m_logicalDevice, dummyMatrices);
    m_lightingGlobalUniformChain.Update(&m_logicalDevice, dummyLights);
#endif
}

void Vulkan::BeginMainCommandBuffer()
{
    m_isRecording = true;
    m_currCommandBuffer->Begin(false);
    MarkerBegin("render");

    ResetQueryPool();

    // client needs to start a pass, eg. with PassChain.Begin(device)
}

void Vulkan::EndCopyCommandBuffer()
{
    MatrixEndFrame(m_copyCommandBuffer);
    m_vertGlobalUniformChain.EndFrame(m_perFrameBuffer, m_acquiredImageIndex);
    m_lightingGlobalUniformChain.EndFrame(m_perFrameBuffer, m_acquiredImageIndex);

    MarkerEnd(m_copyCommandBuffer);

    m_perFrameBuffer.PFB_EndFrame();
    m_copyCommandBuffer->End();
}

void Vulkan::EndMainCommandBuffer()
{
    MarkerEnd();
    WriteNextTimestamp("frame end");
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

    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR || result == VK_ERROR_DEVICE_LOST || m_frameBufferResized)
    {
        m_frameBufferResized = false;
        RecreateSwapChain();
    }
    else
        assert(result == VK_SUCCESS);

#if 1 // #ROTATE_FIX
    // i don't understand why this is necessary
    VkSurfaceCapabilitiesKHR surface_properties;
    VK_CHECK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(m_foundPhysicalDevice,
            m_windowSurface.Get(),
            &surface_properties));

    if (surface_properties.currentExtent.width != g_device->GetWidth() ||
        surface_properties.currentExtent.height != g_device->GetHeight() ||
        surface_properties.currentTransform != m_swapChain.GetTransform())
    {
        Log("stale data\n");
        RecreateSwapChain();
    }
#endif

    //
    m_swapChain.NextFrame();

    m_currCommandBuffer = nullptr;
    m_copyCommandBuffer = nullptr;
    gVulkan.m_currPipeline = nullptr; // this is sane, but wndproc can also cause PassChain to be recreated which could delete ref to this

    //
    m_descriptorPoolManager->Tick();
}

//
// Matrix
//

void Vulkan::MatrixBeginFrame(CommandBuffer* commandBuffer)
{
    m_nextObjectIndex = 0;

    m_objectMatrixUniformChain.BeginFrame(m_perFrameBuffer, gVulkan.m_acquiredImageIndex);
}

void Vulkan::MatrixEndFrame(CommandBuffer* commandBuffer)
{
    m_objectMatrixUniformChain.EndFrame(m_perFrameBuffer, m_acquiredImageIndex);
}

//
// Debug Markers
//

void Vulkan::MarkerBegin(const char* text, CommandBuffer* commandBuffer)
{
    if (!commandBuffer)
        commandBuffer = m_currCommandBuffer;

    VulkanDebug::MarkerBegin(text, commandBuffer->Get());
}

void Vulkan::MarkerEnd(CommandBuffer* commandBuffer)
{
    if (!commandBuffer)
        commandBuffer = m_currCommandBuffer;

    VulkanDebug::MarkerEnd(commandBuffer->Get());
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

void Vulkan::GetMemStats(MemStats& memStats) const
{
    m_logicalDevice.GetMemStats(memStats);
}

//
// definitely a hack
//

void Vulkan::FlushDeferredDestroy()
{
    m_logicalDevice.GetQueue()->Wait();

    for(size_t i = 0; i < m_swapChain.GetNum() + 1; ++i)
        DeferredDestroy::Tick(m_swapChain.GetNum());
}

//
// https://github.com/KhronosGroup/Vulkan-Docs/blob/master/appendices/VK_KHR_performance_query.txt
// and http://kylehalladay.com/blog/tutorial/vulkan/2017/08/30/Vulkan-Uniform-Buffers-pt2.html
//

#ifdef ENABLE_QUERY_POOL
void Vulkan::InitQueryPool()
{
    for(size_t i = 0; i < QueryPoolRingBufferSize; ++i)
    { 
        VkQueryPoolCreateInfo createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
        createInfo.queryType = VK_QUERY_TYPE_TIMESTAMP;
        createInfo.queryCount = MaxQueries;

        VK_CHECK(vkCreateQueryPool(GetVkDevice(), &createInfo, nullptr, &m_frameQuery[i].m_queryPool));
        m_frameQuery[i].m_queryIndex = 0;
    }

    m_frameWriteIndex = 0;
    m_renderTime = 0U;
}

void Vulkan::ResetQueryPool()
{
    GetQueryPoolResults();

    FrameQuery& frameQuery = m_frameQuery[m_frameWriteIndex];
    
    vkCmdResetQueryPool(m_currCommandBuffer->Get(), frameQuery.m_queryPool, 0, MaxQueries);
    frameQuery.m_queryIndex = 0;
}

void Vulkan::WriteNextTimestamp(const char* name)
{
    FrameQuery& frameQuery = m_frameQuery[m_frameWriteIndex];

    // if zero, we don't support timestamp queries :(
    // https://www.khronos.org/registry/vulkan/specs/1.2-extensions/html/vkspec.html#queries-timestamps
    // i suspect querying VK_KHR_PERFORMANCE_QUERY_EXTENSION_NAME would also have been a good idea
    if (m_logicalDevice.GetTimestampValidBits())
    {
        assert(frameQuery.m_queryIndex < MaxQueries);
        frameQuery.m_queryName[frameQuery.m_queryIndex] = name;

        vkCmdWriteTimestamp(m_currCommandBuffer->Get(), VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, frameQuery.m_queryPool, frameQuery.m_queryIndex++);
    }
}

void Vulkan::GetQueryPoolResults()
{
    VkPerformanceCounterResultKHR results[MaxQueries];
    size_t readIndex = (m_frameWriteIndex + QueryPoolRingBufferSize - 1) % QueryPoolRingBufferSize;
    FrameQuery& frameQuery = m_frameQuery[readIndex];
    Timer timer;

    VkResult result = vkGetQueryPoolResults(GetVkDevice(), frameQuery.m_queryPool, 0, frameQuery.m_queryIndex, sizeof(results), &results, sizeof(results[0]), 0);
    if (result == VK_SUCCESS)
    {
        m_passTimings.clear();

        struct Help
        {
            static uint32_t TimestampDeltaToMicroseconds(uint32_t timestampDelta)
            {
                // in testing, timestampPeriod is 1.0 so this was pointless, but we should do it anyway
                float nsDeltaF = (float)timestampDelta * gVulkan.m_physicalDeviceProperties.limits.timestampPeriod;
                float usDeltaF = nsDeltaF / 1000.0f;
                uint32_t usDelta = (uint32_t)usDeltaF;
                return usDelta;
            }
        };

        for (int i = 0; i < (int)frameQuery.m_queryIndex - 1; ++i)
        {
            // TODO: this is all very uint32 based, i suspect we should use GetTimestampValidBits() as i mention above
            PassTiming timing;
            timing.name = frameQuery.m_queryName[i];
            timing.time = Help::TimestampDeltaToMicroseconds(results[i + 1].uint32 - results[i].uint32);

            #ifdef DEBUG_LOG_PASS_TIMINGS
            Log("%s:%I64dus ", frameQuery.m_queryName[i], (int)timing.time);
            #endif

            m_passTimings.push_back(timing);
        }
        if (frameQuery.m_queryIndex)
            m_renderTime = Help::TimestampDeltaToMicroseconds(results[frameQuery.m_queryIndex - 1].uint32 - results[0].uint32);

        #ifdef DEBUG_LOG_PASS_TIMINGS
        Log(" (read time: %f ms)\n", timer.Update() * 1000.0f);
        #endif
    }
    else
    {
        // i thought.... this should only happen at startup, when the query genuinely isn't valid because the ring buffer hasn't been filled
        // we can force a wait by using VK_QUERY_RESULT_WAIT_BIT, but i've seen that be 2ms, so it sounds like a waste
        //m_renderTime = 0;
        Log("not ready\n");
    }

    m_frameWriteIndex = (m_frameWriteIndex + 1) % QueryPoolRingBufferSize;
}

void Vulkan::DoneQueryPool()
{
    for (size_t i = 0; i < QueryPoolRingBufferSize; ++i)
        vkDestroyQueryPool(GetVkDevice(), m_frameQuery[i].m_queryPool, nullptr);
}
#else
void Vulkan::InitQueryPool()
{
}

void Vulkan::ResetQueryPool()
{
}

void Vulkan::WriteNextTimestamp(const char* name)
{
}

void Vulkan::GetQueryPoolResults()
{
}

void Vulkan::DoneQueryPool()
{
}
#endif

//
// 
//

void Vulkan::CMD_BindDescriptorSetsToCurrentPipeline(const char* name, const uint32_t firstSetIndex, const DescriptorSetChain** chains, const size_t numChains, const uint32_t* dynamicOffsets, const size_t numDynamicOffsets)
{
    int swapIndex = m_acquiredImageIndex;

    // check if everything has been set
    #ifdef VK_VALIDATE_BINDINGS
    if (m_currPipeline) // TODO: hack so we can SetGlobalBuffer() prior to a pipeline set
    {
        BindValidator validator(m_currPipeline);
        validator.ValidateDescriptorSets(name, chains, numChains);
    }
    #endif

    // create VkDescriptorSet[] from DescriptorSetChain*[]
    std::array<VkDescriptorSet, MaxDescriptorSetsToBind> vkDescriptorSets;

    for (int i = 0; i < numChains; ++i)
        vkDescriptorSets[i] = chains[i]->Get(swapIndex);

    // bind (descriptor sets can be used with any pipeline with a compatible layout)
    // (untested) assumption is that if we're setting the material chain, then we have a variable layout, otherwise anything we set is generic and the global layout is ok
    const PipelineLayout& pipelineLayout = m_currPipeline ? m_currPipeline->m_pipelineLayout : m_globalPipelineLayout;
    m_currCommandBuffer->BindDescriptorSets(
        pipelineLayout.Get(),
        firstSetIndex,
        (uint32_t)numChains,
        vkDescriptorSets.data(),
        dynamicOffsets, numDynamicOffsets);
}

void Vulkan::CMD_SetPushConstants(const PushConstants& pushConstants)
{
    assert(m_currPipeline); // vkCmdPushConstants() needs a vkPipelineLayout so it's safest to just require a pipeline is set
    const PipelineLayout& pipelineLayout = m_currPipeline ? m_currPipeline->m_pipelineLayout : m_globalPipelineLayout;
    m_currCommandBuffer->PushConstants(pipelineLayout.Get(), Vulkan::PushConstantsStageMask, (void*)&pushConstants, sizeof(pushConstants));
}
