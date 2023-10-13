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
#include "RenderAPI/Vulkan/Derived/VulkanPass.h"
#include "RenderAPI/Vulkan/Derived/VulkanPipelineState.h"
#include "RenderAPI/Vulkan/Derived/VulkanMaterial.h"
#include "RenderAPI/Vulkan/Derived/VulkanTexture.h"
#include "RenderAPI/Vulkan/Derived/VulkanTextureSampler.h"
#include "RenderAPI/Vulkan/Util/VulkanBindValidator.h"
#include "RenderAPI/Vulkan/Util/DescriptorPoolManager/Manager.h"
#include "RenderAPI/Vulkan/Util/DescriptorPoolManager/Options.h"
#include "RenderAPI/DeviceTimer.h"

#ifdef _WINDOWS
    #pragma comment(lib, "vulkan-1.lib")
#elif defined ANDROID
    #pragma comment(lib, "libvulkan.so")
#endif

// rather than setting a full ObjectRenderData and setting global lights
// we just set push constants containing the data for this light (currently only used in StencilLighting)
//#define VULKAN_USE_SINGLE_LIGHT_PUSH_CONSTANTS

//#define DEBUG_LOG_PASS_TIMINGS

#if VK_HEADER_VERSION > 126
    #define ENABLE_QUERY_POOL // disable for sdk < 1.1.130.0
#endif

const size_t PerFrameBufferSize = 4 * 1024 * 1024;

Vulkan gVulkan;

Vulkan::Vulkan()
    : m_setupParam(nullptr)
    , m_frameBufferResized(false)
    , m_currCommandBuffer(nullptr)
{
    WhitelistValidationErrors();
}

// BestPractices errors only seem to occur with ALLOW_DEBUG_UTILS defined, others seem to occur with debug report
void Vulkan::WhitelistValidationErrors()
{
#if 0 // not getting this on 1.3.239.0 - so removing it
    // cursed error messages
    // - https://github.com/KhronosGroup/Vulkan-ValidationLayers/pull/4519 added this error message
    // - https://github.com/KhronosGroup/Vulkan-ValidationLayers/commit/0855e59b13aebfc94227879737fdb51d360c3322 removes it again
    // it's found in vulkansdk relase 1.3.236
    // - the code is enforcing that any renderpass input has a descriptor bound with the same image (which i abide by)
    //   but it only checks VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT, while i just use generic VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER/VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE
    // - it's not super hard to fix my references to these
    //   - LightingDescriptorSetBinding_ShadowMapTexture needs to be declared as Input and then written as such in its chain write
    //   - VulkanMaterial needs to write VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT (however, this seriously complicates 'combined image sampler' handling)
    // - VulkanPass uses GetRTV() instead of SRV as a filthy workaround to make sure both depth and stencil aspects are changed.
    //   we can plumb this through by adding TextureViewData::Flag_DepthRead (and Flag_Combined)
    //   and make sure we avoid aspect filtering in this case in VulkanTexture::CreateTextureViewResource()
    //   which we'd do to make sure both aspects are transitioned, 
    //   but the validation layers then complain that you can't set both aspects for either of the depthstencil layouts
    VulkanDebug::WhitelistValidationError(0x242cb6b8, "VUID-vkCmdDraw-None-02686");
    VulkanDebug::WhitelistValidationError(0xe91b58a0, "VUID-vkCmdDrawIndexed-None-02686");
#endif

#if 0 // not necessary any more. as well as the extension, you need to use VkPhysicalDeviceMaintenance4FeaturesKHR
    // Performance warning, should be disabled by VK_KHR_maintenance4, but doesn't seem to work
    VulkanDebug::WhitelistValidationError(0x0609a13b, "UNASSIGNED-CoreValidation-Shader-OutputNotConsumed");
#endif

    // Performance warning due to VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT use
    // - we create few command pools (With above flag), then allocate command buffers from these.
    // - the flag adds an implicit vkBeginCommandBuffer()
    // - the recommendation is that you instead create multiple pools, then reset the entire pool rather than just the command buffer.
    // - see also: https://www.reddit.com/r/vulkan/comments/5zwfot/whats_your_command_buffer_allocation_strategy/
    // - i don't think i churn enough for this to be a problem, but it's worth remembering
    // vkCreateCommandPool(): VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT is set. Consider resetting entire pool instead.
    VulkanDebug::WhitelistValidationError(0x8728e724, "UNASSIGNED-BestPractices-vkCreateCommandPool-command-buffer-reset");

    // SPIRV code generation errors #NonSemanticShaderDebugDodgySpirv
    // - technically, the error text for all of these is UNASSIGNED-CoreValidation-Shader-InconsistentSpirv
    //   but by defining them with the individual we can 1/ catch new variants 2/ catch them in GLSLangCompiler.cpp too (more details there)
    VulkanDebug::WhitelistValidationError(0x006bbb14, "All OpVariable instructions in a function must be the first instructions in the first block");
    VulkanDebug::WhitelistValidationError(0x006bbb14, "NonSemantic.Shader.DebugInfo.100 DebugDeclare: expected operand Variable must be a result id of OpVariable or OpFunctionParameter");
    VulkanDebug::WhitelistValidationError(0x006bbb14, "[VUID-StandaloneSpirv-Offset-04663]");

    // Best practices: presumably they'd rather i manage the allocation myself, or use VMA
    VulkanDebug::WhitelistValidationError(0x58781063, "UNASSIGNED-BestPractices-vkAllocateMemory-too-many-objects");
    VulkanDebug::WhitelistValidationError(0xdc18ad6b, "UNASSIGNED-BestPractices-vkAllocateMemory-small-allocation");
    VulkanDebug::WhitelistValidationError(0xb3d4346b, "UNASSIGNED-BestPractices-vkBindMemory-small-dedicated-allocation");

#if 1 // deferred-only bug using tiles texture (which is 3d, ie. has Texutre->GetDepth() > 1, possibly could view as a 2d array)
    // [FIXME] vkCreateFramebuffer(): VkFramebufferCreateInfo attachment #0 has an image view type of VK_IMAGE_VIEW_TYPE_3D The Vulkan spec states:
    //   If flags does not include VK_FRAMEBUFFER_CREATE_IMAGELESS_BIT,
    //   each element of pAttachments must have been created with VkImageViewCreateInfo::viewType not equal to VK_IMAGE_VIEW_TYPE_3D
    //   (https://vulkan.lunarg.com/doc/view/1.3.239.0/windows/1.3-extensions/vkspec.html#VUID-VkFramebufferCreateInfo-flags-04113)
    // - imageless seems a peculiar direction and requires a 'pNext' on both the device & framebuffer
    VulkanDebug::WhitelistValidationError(0xd78d2a74, "VUID-VkFramebufferCreateInfo-flags-04113");
#endif

#if 0 // search for error string for fix
    // [FIXME] vkCmdDraw: Descriptor set VkDescriptorSet 0xed385f0000000325[00000325 1a59cdec pass-mainScene-applyLight-ac866335 DescriptorSet] 
    // Sampler (VkSampler 0xc5ee210000000323[]) is set to use VK_FILTER_LINEAR with compareEnable is set to VK_FALSE, 
    // but image view's (VkImageView 0xede7ca0000000328[00000328 mainScene-tiles-SRV]) format (VK_FORMAT_R16G16_UINT) 
    // does not contain VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT in its format features. 
    // The Vulkan spec states: If a VkSampler created with magFilter or minFilter equal to VK_FILTER_LINEAR and compareEnable equal to VK_FALSE 
    // is used to sample a VkImageView as a result of this command, 
    // then the image view's format features must contain VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT 
    // (https://vulkan.lunarg.com/doc/view/1.3.239.0/windows/1.3-extensions/vkspec.html#VUID-vkCmdDraw-magFilter-04553)
    VulkanDebug::WhitelistValidationError(0x6b4ef9a3, "VUID-vkCmdDraw-magFilter-04553");
#endif

#if 0
    // [FIXME] afaics i got the oneShot logic round the wrong way in CommandBuffer::Begin(); reversed
    VulkanDebug::WhitelistValidationError(0xe879dad4, "UNASSIGNED-BestPractices-vkBeginCommandBuffer-simultaneous-use");
#endif

#if 0
    // AFAICS only required if we couldn't enable VK_KHR_MAINTENANCE_4_EXTENSION_NAME
    VulkanDebug::WhitelistValidationError(0x0609a13b, "UNASSIGNED-CoreValidation-Shader-OutputNotConsumed");
#endif
}

void Vulkan::Init(WindowSurface::TSetupParam setupParam, const LogicalDevice::SRGBFlags srgbFlags)
{
    Log("[VULKAN-INIT] Instance::Instance()\n");
    m_instance.Init();

    m_setupParam = setupParam;
    m_supportsSingleLightPushConstants = false;
    m_isRecording = false;
    m_attached = false;

    m_windowSurface.Init(&m_instance, setupParam);

    Log("[VULKAN-INIT] PhysicalDevice::Find()\n");
    m_foundPhysicalDevice = PhysicalDevice::Find(m_instance.Get(), m_windowSurface.Get());
    vkGetPhysicalDeviceProperties(m_foundPhysicalDevice, &m_physicalDeviceProperties);

    Log("[VULKAN-INIT] LogicalDevice::Init()\n");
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
    // this is particularly important for Graph, which creates FrameBuffers which reference the 'VkImage's from the swap chain.
    // it will call our Vulkan::Detach()/Attach() afterwards
    Device* device = Device::Get();

    DoneCommandBuffers();
    vkDeviceWaitIdle(GetVkDevice());
    DoneDefaultRenderPassSetup(); // gVulkan.m_defaultPass is referenced in VulkanPipelineState::Create()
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
    Log("rotation: %f degrees, %d x %d\n", degrees, g_device->GetUnscaledWidth(), g_device->GetUnscaledHeight());
    g_device->SetPreRotateMatrix(mat);

    //
    m_passTimings.clear();

    m_attached = true;
}

void Vulkan::Detach()
{
    vkDeviceWaitIdle(gVulkan.GetVkDevice()); // TODO: i think this should call the Queue function?

    VulkanPass::StaticDestroyVkRenderPasses();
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
    m_descriptorPoolManager = new DescriptorPoolManager;
    m_descriptorPoolManager->Init();

    memset(m_descriptorSetLayout, 0, sizeof(m_descriptorSetLayout));

    // DescriptorSet_View
    {
        DescriptorSetLayout::Bindings bindings;

        bindings.AddUniformBuffers(ViewDescriptorSetBinding_GlobalUniforms,   1, VkShaderStageFlagBits(VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT), true);

        m_descriptorSetLayout[DescriptorSet_View] = m_descriptorPoolManager->CreateLayout(bindings, ResourceName("view"));
    }

    // DescriptorSet_Material
    {
        DescriptorSetLayout::Bindings bindings;
        
        #ifdef FALLBACK_USE_LEGACY_LAYOUT
        {
            using namespace LegacyFixedMaterialLayout;

            for (size_t i = 0; i < MaxMaterialCombinedImageSamplers_Vert; ++i)
                bindings.AddCombinedImageSamplerLayouts(MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture + (int)i, 1, VK_SHADER_STAGE_VERTEX_BIT);

            for (size_t i = 0; i < MaxMaterialCombinedImageSamplers_Frag; ++i)
                bindings.AddCombinedImageSamplerLayouts(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + (int)i, 1, VK_SHADER_STAGE_FRAGMENT_BIT);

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
        }

        m_descriptorSetLayout[DescriptorSet_Material] = m_descriptorPoolManager->CreateLayout(bindings, ResourceName("static material"), &m_staticMaterialDescriptorSetLayoutHash);
        #else
        // deliberately leave this uninitialised
        #endif
    }

    // DescriptorSet_Lighting
    {
        DescriptorSetLayout::Bindings bindings;

        bindings.AddUniformBuffers(LightingDescriptorSetBinding_LightingUniforms, 1, VK_SHADER_STAGE_FRAGMENT_BIT, true);
        // >> currently unused: deferred lighting stores it in the material descriptor set, because it's a custom pass anyway (weird, but ok)
        //    and forward lighting doesn't currently support tiled lighting
        bindings.AddStorageBuffers(LightingDescriptorSetBinding_TiledLightIndices, 1, VK_SHADER_STAGE_FRAGMENT_BIT, false);
        bindings.AddStorageBuffers(LightingDescriptorSetBinding_TiledLights, 1, VK_SHADER_STAGE_FRAGMENT_BIT, false);
        // <<
        bindings.AddImage(LightingDescriptorSetBinding_ShadowMapTexture, 1, VK_SHADER_STAGE_FRAGMENT_BIT);
        bindings.AddSampler(LightingDescriptorSetBinding_ShadowMapSampler, 1, VK_SHADER_STAGE_FRAGMENT_BIT);

        m_descriptorSetLayout[DescriptorSet_Lighting] = m_descriptorPoolManager->CreateLayout(bindings, ResourceName("lighting"));
    }

#ifdef ENABLE_SKINNING
    // DescriptorSet_Skinning
    {
        DescriptorSetLayout::Bindings bindings;

        bindings.AddStorageBuffers(SkinningDescriptorSetBindings_BoneMatrices, 1, VK_SHADER_STAGE_VERTEX_BIT, false);

        m_descriptorSetLayout[DescriptorSet_Skinning] = m_descriptorPoolManager->CreateLayout(bindings, ResourceName("skinning"));
    }
#endif

    // DescriptorSet_Object
    {
        DescriptorSetLayout::Bindings bindings;

        bindings.AddUniformBuffers(ObjectDescriptorSetBinding_ObjectMatrixUniforms, 1, VK_SHADER_STAGE_VERTEX_BIT, true);

        m_descriptorSetLayout[DescriptorSet_Object] = m_descriptorPoolManager->CreateLayout(bindings, ResourceName("object"));
    }
}

void Vulkan::DoneDescriptorSetLayout()
{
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
    for (int i = 0; i < MaxShadowConfig; ++i)
    {
        char name[64];
        sprintf(name, "LightingGlobal[%d]", i);
        m_lightingGlobalUniformChain[i].Init(&m_logicalDevice, numLightingSlots, numSwapIndex, true, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, name);
    }
    m_skinningNullUniformChain.Init(&m_logicalDevice, MaxViews, numSwapIndex, false, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, "SkinningNull");
    m_objectMatrixUniformChain.Init(&m_logicalDevice, MaxObjectsPerScene, numSwapIndex, true, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, "PerObjectData"); // TODO: surely this needs *MaxViews?
}

void Vulkan::DoneUniformBuffers()
{
    m_vertGlobalUniformChain.Done(&m_logicalDevice);
    for (int i = 0; i < MaxShadowConfig; ++i)
        m_lightingGlobalUniformChain[i].Done(&m_logicalDevice);
    m_skinningNullUniformChain.Done(&m_logicalDevice);
    m_objectMatrixUniformChain.Done(&m_logicalDevice);
}

//
// DescriptorPool (to hold our descriptors)
//

void Vulkan::InitDescriptorPool()
{
    int numSwapIndex = (int)m_swapChain.GetNum();

    memset(m_descriptorPool, 0, sizeof(m_descriptorPool));

    m_descriptorPool[DescriptorSet_View    ] = m_descriptorPoolManager->FindOrCreatePool(m_descriptorSetLayout[DescriptorSet_View    ], numSwapIndex * 1);
    #ifdef FALLBACK_USE_LEGACY_LAYOUT
    m_descriptorPool[DescriptorSet_Material] = m_descriptorPoolManager->FindOrCreatePool(m_descriptorSetLayout[DescriptorSet_Material], numSwapIndex * MaxMaterials);
    #endif
    m_descriptorPool[DescriptorSet_Lighting] = m_descriptorPoolManager->FindOrCreatePool(m_descriptorSetLayout[DescriptorSet_Lighting], numSwapIndex * MaxShadowConfig);
    #ifdef ENABLE_SKINNING
    m_descriptorPool[DescriptorSet_Skinning] = m_descriptorPoolManager->FindOrCreatePool(m_descriptorSetLayout[DescriptorSet_Skinning], numSwapIndex * MaxSkinnedObjects);
    #endif
    m_descriptorPool[DescriptorSet_Object  ] = m_descriptorPoolManager->FindOrCreatePool(m_descriptorSetLayout[DescriptorSet_Object  ], numSwapIndex * 1);
}

void Vulkan::DoneDescriptorPool()
{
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

        m_descriptorPoolManager->InitDescriptorSetChainFromGlobalPool(descriptorSetChain, descriptorSetIndex, "View", false);

        DescriptorSetChain::ChainWrites chainWrites(descriptorSetChain);
        m_vertGlobalUniformChain.ChainWriteUniformBuffer(chainWrites, ViewDescriptorSetBinding_GlobalUniforms);
        chainWrites.Write(vkLogicalDevice, *m_descriptorSetLayout[descriptorSetIndex]);
    }

    // DescriptorSet_Material is handled in VulkanMaterial.h

    // DescriptorSet_Lighting
    // - for each swapImage: bind in each uniform buffer at its appropriate index
    for(int i = 0; i < MaxShadowConfig; ++i)
    {
        DescriptorSets descriptorSetIndex = DescriptorSet_Lighting;
        DescriptorSetChain& descriptorSetChain = m_lightingDescriptorSetChain[i];

        m_descriptorPoolManager->InitDescriptorSetChainFromGlobalPool(descriptorSetChain, descriptorSetIndex, "Lighting", true);

        DescriptorSetChain::ChainWrites chainWrites(descriptorSetChain);
        m_lightingGlobalUniformChain[i].ChainWriteUniformBuffer(chainWrites, LightingDescriptorSetBinding_LightingUniforms);
        chainWrites.Write(vkLogicalDevice, *m_descriptorSetLayout[descriptorSetIndex]);
    }
    memset(m_shadowConfigAllocated, 0, sizeof(m_shadowConfigAllocated));
    m_shadowConfigAllocated[0] = true; // allocate a 'default'

    // DescriptorSet_Skinning is mostly handled by VulkanStructuredBuffer

    // DescriptorSet_Object
    {
        DescriptorSets descriptorSetIndex = DescriptorSet_Object;
        DescriptorSetChain& descriptorSetChain = m_objectDescriptorSetChain;

        m_descriptorPoolManager->InitDescriptorSetChainFromGlobalPool(descriptorSetChain, descriptorSetIndex, "Object", false);

        DescriptorSetChain::ChainWrites chainWrites(descriptorSetChain);
        m_objectMatrixUniformChain.ChainWriteUniformBuffer(chainWrites, ObjectDescriptorSetBinding_ObjectMatrixUniforms);
        chainWrites.Write(vkLogicalDevice, *m_descriptorSetLayout[descriptorSetIndex]);
    }
}

void Vulkan::DoneDescriptorSets()
{
    // works without this, but for the sake of clarity...
    m_descriptorPoolManager->DoneDesciptorSetChain(m_viewDescriptorSetChain, m_descriptorPool[DescriptorSet_View], false);
    for (int i = 0; i < MaxShadowConfig; ++i)
        m_descriptorPoolManager->DoneDesciptorSetChain(m_lightingDescriptorSetChain[i], m_descriptorPool[DescriptorSet_Lighting], true);
    // Materials should already have been cleaned up by this point
    // Skinning should be too - see comment in InitDescriptorSets()
    m_descriptorPoolManager->DoneDesciptorSetChain(m_objectDescriptorSetChain, m_descriptorPool[DescriptorSet_Object], false);

    // clunky call to make sure any DescriptorSet deletes are processed before we destroy the pools which own them
    FlushDeferredDestroy();
}

// this isn't intended to be called per frame, just during startup, so we'll descriptor write for the whole swapchain
void Vulkan::Shadow_Attach(VulkanTexture* texture, const TextureSamplerSetup& samplerSetup, ShadowAttachData& outShadowAttachData)
{
    VkDevice vkLogicalDevice = GetVkDevice();

    int shadowConfigID = -1;
    for (int i = 0; i < MaxShadowConfig; ++i)
        if (!m_shadowConfigAllocated[i])
        {
            m_shadowConfigAllocated[i] = true;
            shadowConfigID = i;
            break;
        }
    assert(shadowConfigID != -1);
    outShadowAttachData.m_shadowConfigID = shadowConfigID;

    // we could avoid using Device and create the sampler ourselves, but surely dx will have the same problem
    VulkanTextureSampler* textureSampler = (VulkanTextureSampler*)g_device->CreateTextureSampler(samplerSetup);
    outShadowAttachData.m_textureSampler = textureSampler;

    // note: no need to set ShadowAttachData::m_SRV (for later) on vulkan, we'll just write the descriptor once here

    // the following is technically incorrect; m_lightingDescriptorSetChain is global state (not shadow caster state).
    // to fix it we'd need seperate data (descriptor set chain?), possibly per-view
    DescriptorSetChain::ChainWrites chainWrites(m_lightingDescriptorSetChain[shadowConfigID]);

    // VulkanMaterial normally does descriptor writes, rather than VulkanTexture
    std::vector<VkImageView> vkImageViews;
    TextureViewData dummyViewData;
    dummyViewData.m_mipIndex = TextureViewData::AllMips; // see comment in TextureViewData ctor, this code is getting everywhere
    dummyViewData.m_layerIndex = TextureViewData::AllLayers;
    size_t numImages = texture->GetNumImages();
    for (int i = 0; i < m_swapChain.GetNum(); ++i)
    {
        int index = (numImages == 1) ? 0 : i; // don't really understand how there is only one image
        VkImageView vkImageView = texture->GetSRV(dummyViewData, index);
        vkImageViews.push_back(vkImageView);
    }
    #ifdef IMAGE_FORCE_GENERAL
    chainWrites.SetSampledImage(LightingDescriptorSetBinding_ShadowMapTexture, vkImageViews, VK_IMAGE_LAYOUT_GENERAL);
    #else
    chainWrites.SetSampledImage(LightingDescriptorSetBinding_ShadowMapTexture, vkImageViews, /*VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL*/VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);
    #endif
    chainWrites.SetSampler(LightingDescriptorSetBinding_ShadowMapSampler, textureSampler->m_imageSampler.m_vkSampler);

    chainWrites.Write(vkLogicalDevice, *m_descriptorSetLayout[DescriptorSet_Lighting]);
}

void Vulkan::Shadow_Detach(ShadowAttachData& shadowAttachData)
{
    assert(shadowAttachData.m_shadowConfigID != -1);
    m_shadowConfigAllocated[shadowAttachData.m_shadowConfigID] = false;

    delete shadowAttachData.m_textureSampler;
    shadowAttachData.m_textureSampler = nullptr;
    shadowAttachData.m_shadowConfigID = -1;
}

//
// all GraphicsPipelines need to have an associated PipelineLayout,
// this describes the descriptor layouts used by the pipeline.
// 
// original design: make one PipelineLayout with enough space to cover
// - some global data
// - some per-material data
// - some push constants
// and use it for everything
// 
// revised design: make a global one which is a bit of a hack to get things set up and use it as little as possible
//

void Vulkan::InitGlobalPipelineLayout()
{
    // deliberately only bind up to DescriptorSet_Material
    // 
    // we only need m_globalPipelineLayout when setting up DescriptorSet_View and DescriptorSet_Lighting at the start of the frame anyway
    // so we should be able to get away with a partial descriptor set bind - see comment in CMD_BindDescriptorSetsToCurrentPipeline()
    m_globalPipelineLayout.Init(
        &m_logicalDevice,
        (const DescriptorSetLayout**)m_descriptorSetLayout, DescriptorSet_Material,
        PushConstantsStageMask, sizeof(PushConstants));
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
        PassSetup renderPassSetup;
        char renderPassSetupName[256];
        sprintf(renderPassSetupName, "DummyRP-%doutputs", (int)i);
        renderPassSetup.m_name = renderPassSetupName;

        for (int o = 0; o < std::max(1, i); ++o)
        {
            PassSetup::Output output;
            output.m_name = "DummyOutput";
            output.m_needLayout = TextureLayout_Write;
            output.m_nextLayout = TextureLayout_Write;
            output.m_texture = m_dummyOutputTexture;
            output.m_viewData.m_mipIndex = 0;
            output.m_viewData.m_layerIndex = 0;
            output.m_loadOp = LoadOp::Clear;
            output.m_isPresent = false;
            renderPassSetup.m_outputs.push_back(output);
        }

        m_defaultPass[i] = (VulkanPass*)g_device->CreatePass(ResourceName(renderPassSetupName), renderPassSetup); // TODO: bit weird to specify the name when it's part of the setup already
    }
}

void Vulkan::DoneDefaultRenderPassSetup()
{
    for (size_t i = 0; i <= MaxOutputsPerDefaultRenderPass; ++i)
        delete m_defaultPass[i];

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

    m_numVerticesDrawn = 0;
}

void Vulkan::BeginCopyCommandBuffer()
{
    m_copyCommandBuffer->Begin(true);
    MarkerBegin("copy", m_copyCommandBuffer);

    m_perFrameBuffer.BeginFrame(m_acquiredImageIndex, m_copyCommandBuffer);

    MatrixBeginFrame(m_copyCommandBuffer);
    m_vertGlobalUniformChain.BeginFrame(m_perFrameBuffer, gVulkan.m_acquiredImageIndex);
    for (int i = 0; i < MaxShadowConfig; ++i)
        m_lightingGlobalUniformChain[i].BeginFrame(m_perFrameBuffer, gVulkan.m_acquiredImageIndex);

#if 1 // testing: deliberately use first slot, to check other slots work
    PerViewConstantBuffer dummyMatrices;
    DeviceMultiLightData dummyLights;
    m_vertGlobalUniformChain.Update(&m_logicalDevice, dummyMatrices);
    for (int i = 0; i < MaxShadowConfig; ++i)
        m_lightingGlobalUniformChain[i].Update(&m_logicalDevice, dummyLights);
#endif
}

void Vulkan::BeginMainCommandBuffer()
{
    m_isRecording = true;
    m_currCommandBuffer->Begin(true);
    MarkerBegin("render");

    ResetQueryPool();

    // client needs to start a pass, eg. with Graph.Begin(device)
}

void Vulkan::EndCopyCommandBuffer()
{
    MatrixEndFrame(m_copyCommandBuffer);
    m_vertGlobalUniformChain.EndFrame(m_perFrameBuffer, m_acquiredImageIndex);
    for (int i = 0; i < MaxShadowConfig; ++i)
        m_lightingGlobalUniformChain[i].EndFrame(m_perFrameBuffer, m_acquiredImageIndex);

    MarkerEnd(m_copyCommandBuffer);

    m_perFrameBuffer.PFB_EndFrame();
    m_copyCommandBuffer->End();
}

void Vulkan::EndMainCommandBuffer()
{
    FrameStatsHelper::Get().SetNumVerticesDrawn(m_numVerticesDrawn);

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

    if (surface_properties.currentExtent.width  != g_device->GetUnscaledWidth() ||
        surface_properties.currentExtent.height != g_device->GetUnscaledHeight() ||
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
    gVulkan.m_currPipeline = nullptr; // this is sane, but wndproc can also cause Graph to be recreated which could delete ref to this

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

    bool ok = (frameQuery.m_queryIndex > 0);
    if (ok)
    {
        VkResult result = vkGetQueryPoolResults(GetVkDevice(), frameQuery.m_queryPool, 0, frameQuery.m_queryIndex, sizeof(results), &results, sizeof(results[0]), 0);
        ok = (result == VK_SUCCESS);
    }
    if (ok)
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

    VkPipelineLayout vkPipelineLayout;
    if (firstSetIndex + numChains <= DescriptorSet_Material && !m_currPipeline)
    {
        // when we're setting up DescriptorSet_View or DescriptorSet_Lighting we can get away with m_globalPipelineLayout
        vkPipelineLayout = m_globalPipelineLayout.Get();
    }
    else
    {
        // otherwise we do need a valid pipeline
        // note: 
        // - we can get away without having to define values for prior sets in *every* material descriptor set, providing we ensure they are consistent with a prior bind.
        //   see Description in https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/vkCmdBindDescriptorSets.html
        // - you definitely have to be careful about the declaration order of your descriptor sets to be able to get away with this though
        //   (eg. you can't set DescriptorSet_Object=3 descriptor before having set DescriptorSet_Material=2)
        assert(m_currPipeline);
        vkPipelineLayout = m_currPipeline->m_pipelineLayout.Get();
    }

#if 0 // TODO: needs addressing, but crazy spammy atm
    if (!m_currPipeline)
        Log("CMD_BindDescriptorSetsToCurrentPipeline() null pipeline\n");
#endif
    const PipelineLayout& pipelineLayout = m_currPipeline ? m_currPipeline->m_pipelineLayout : m_globalPipelineLayout;
    m_currCommandBuffer->BindDescriptorSets(
        vkPipelineLayout,
        firstSetIndex,
        (uint32_t)numChains,
        vkDescriptorSets.data(),
        dynamicOffsets, numDynamicOffsets);
}

void Vulkan::CMD_SetPushConstants(const PushConstants& pushConstants)
{
    assert(m_currPipeline); // vkCmdPushConstants() needs a vkPipelineLayout so it's safest to just require a pipeline is set
    m_currCommandBuffer->PushConstants(m_currPipeline->m_pipelineLayout.Get(), Vulkan::PushConstantsStageMask, (void*)&pushConstants, sizeof(pushConstants));
}
