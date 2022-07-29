// design goal is to remove as much data as possible from Device.h because
// - large portions of the codebase are dependant on Device.h
// - we can avoid a lot of pointer dereferencing, resulting in faster lookups
// consequently, several classes cannnot be RAII
// ie. they are not initialised until their Init() function is called
// the main obstacle is we don't have an HWND at startup

#pragma once
#include "stdafx.h"
#include "RenderAPI/Vulkan/Abstractions/Instance.h"
#include "RenderAPI/Vulkan/Abstractions/WindowSurface.h"
#include "RenderAPI/Vulkan/Abstractions/PhysicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/SwapChain.h"
#include "RenderAPI/Vulkan/Abstractions/PipelineLayout.h"
#include "RenderAPI/Vulkan/Abstractions/DescriptorPool.h"
#include "RenderAPI/Vulkan/Abstractions/DescriptorSetChain.h"
#include "RenderAPI/Vulkan/Abstractions/Image.h"
#include "RenderAPI/Vulkan/Abstractions/CommandBuffer.h"
#include "RenderAPI/Vulkan/Util/VulkanMultiSlotBuffer.h"
#include "RenderAPI/Vulkan/Util/DescriptorPoolManager.h" // TODO: introduce intermediate functions to avoid this
#include "RenderAPI/Core/Light/DeviceLight.h"
#include "RenderAPI/DeviceTypes.h"

#ifdef _WINDOWS
    // TODO: this should really come from cmake,
    // but tbh it's only here as an interim before i rework
    // my 'set' usage (to reduce to 4)
    #define ENABLE_SKINNING
#endif

//#define VULKAN_DUMP_PER_FRAME_IMAGE_REFERENCES

#define VULKAN_USE_DESCRIPTOR_POOL_MANAGER // for global pools

#ifdef VULKAN_USE_DESCRIPTOR_POOL_MANAGER
    // rely exclusively on reflection for bindings in DescriptorSet_Material
    #define FLEXIBLE_MATERIAL_DESCRIPTOR_SET_LAYOUT

    // while we are still using reflection to populate the material, 
    // we can replicate the legacy setup by using a fixed layout
    //#define FALLBACK_USE_LEGACY_LAYOUT // should generally be off
#endif

class Device;
class VulkanTexture;
class VulkanMaterial;
class VulkanRenderPass;
class VulkanShaderCode;
struct VulkanPipelineStateVariantData;
struct MemStats;

struct Vulkan
{
    Vulkan()
        : m_setupParam(nullptr)
        , m_frameBufferResized(false)
        , m_currCommandBuffer(nullptr)
    {

    }

    void Init(WindowSurface::TSetupParam setupParam, const LogicalDevice::SRGBFlags srgbFlags);
    void PostInit();
    void Wait();
    void EarlyDone();
    void Done();

    VkDevice            GetVkDevice() { return m_logicalDevice.GetDevice(); }
    Queue*              GetQueue() { return m_logicalDevice.GetQueue(); }

    void Attach();
    void Detach();
    void RecreateSwapChain();

    void InitDescriptorSetLayout();
    void DoneDescriptorSetLayout();

    void InitUniformBuffers();
    void DoneUniformBuffers();

    void InitDescriptorPool();
    void DoneDescriptorPool();

    void InitDescriptorSets();
    void DoneDescriptorSets();

    void InitGlobalPipelineLayout();
    void DoneGlobalPipelineLayout();

    void InitDefaultRenderPassSetup();
    void DoneDefaultRenderPassSetup();

    void InitCommandBuffers();
    void DoneCommandBuffers();
    void BeginCopyCommandBuffer();
    void BeginMainCommandBuffer();
    void EndCopyCommandBuffer();
    void EndMainCommandBuffer();

    void MatrixBeginFrame(CommandBuffer* commandBuffer);
    void MatrixEndFrame(CommandBuffer* commandBuffer);

    void BeginFrame();
    void Present(bool isQuitting);

    void MarkerBegin(const char* text, CommandBuffer* commandBuffer = nullptr);
    void MarkerEnd(CommandBuffer* commandBuffer = nullptr);

    void RecreateTexture(VulkanTexture* texture, uint32_t newWidth, uint32_t newHeight);

    size_t GetBytesPerPixel(VkFormat format) const;

    void GetMemStats(MemStats& memStats) const;
    void FlushDeferredDestroy();

    // timestamps
    void InitQueryPool();
    void ResetQueryPool();
    void WriteNextTimestamp(const char* name);
    void GetQueryPoolResults();
    void DoneQueryPool();

    // static data
    Instance            m_instance;
    WindowSurface       m_windowSurface;
    VkPhysicalDevice    m_foundPhysicalDevice;
    LogicalDevice       m_logicalDevice;
    SwapChain           m_swapChain;

    static const size_t MaxOutputsPerDefaultRenderPass = 4;
    VulkanRenderPass*   m_defaultRenderPass[MaxOutputsPerDefaultRenderPass + 1];
    VulkanTexture*      m_dummyOutputTexture;

    // probably try and avoid this as it's a bit mad
    Device* g_device;

    // dynamic data
    CommandPool* m_mainCommandPool;
    CommandPool* m_tempCommandPool;
    CommandBuffer* m_tempCommandBuffer;

    PipelineLayout m_globalPipelineLayout;
    DescriptorPoolManager m_descriptorPoolManager;

    static const int MaxSkinnedObjects = 256;

    static const int MaxMaterials = 256;

    #ifdef FLEXIBLE_MATERIAL_DESCRIPTOR_SET_LAYOUT
    #else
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
    #endif

    VkPhysicalDeviceProperties m_physicalDeviceProperties;
    WindowSurface::TSetupParam m_setupParam;
    bool m_frameBufferResized;
    bool m_supportsSingleLightPushConstants;

    // TODO: is there any point in trying to reflect LightData and LightingUniforms from the shader to generated headers? << dx11 portable?

    static const int MaxObjectsPerScene = 512;
    static const size_t TotalPerObjectDataSize = sizeof(PerObjectVertexConstantBuffer) * MaxObjectsPerScene;

    static const size_t MaxBoneMatrices = 65536 / sizeof(glm::matrix);

    static const VkShaderStageFlagBits PushConstantsStageMask = (VkShaderStageFlagBits)(VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT);
    // we define a union because anything we set needs to fit m_globalPipelineLayout
    // sadly this means our Generic has quite a bit of waste
    union PushConstants
    {
        // explicitly define ctor and dtor to prevent vc freaking out
        PushConstants() {}
        ~PushConstants() {}

        struct Generic
        {
            unsigned int objectIndex;
            float fade;
        } m_generic;

        struct SingleLight
        {
            glm::matrix         matrix;
            DeviceLight         light;
        } m_singleLight;
    };

    //
    enum DescriptorSets
    {
        DescriptorSet_View,
        DescriptorSet_Lighting,
        DescriptorSet_Material,
        DescriptorSet_Object,
#ifdef ENABLE_SKINNING
        num_DefaultDescriptorSet,

        DescriptorSet_Skinning = num_DefaultDescriptorSet,
#endif

        num_DescriptorSet
    };
#ifdef VULKAN_USE_DESCRIPTOR_POOL_MANAGER
    DescriptorSetLayout* m_descriptorSetLayout[num_DescriptorSet];
    DescriptorPool* m_descriptorPool[num_DescriptorSet];
    u32 m_staticMaterialDescriptorSetLayoutHash;
#else
    DescriptorSetLayout m_descriptorSetLayout[num_DescriptorSet];
    DescriptorPool m_descriptorPool[num_DescriptorSet];
#endif
    DescriptorSetChain m_viewDescriptorSetChain, m_lightingDescriptorSetChain, m_objectDescriptorSetChain;

    enum ViewDescriptorSetBindings
    {
        ViewDescriptorSetBinding_GlobalUniforms, // view & proj

        num_ViewDescriptorSetBinding
    };

    enum SkinningDescriptorSetBindings
    {
        SkinningDescriptorSetBindings_BoneMatrices,
    };

    #ifdef FLEXIBLE_MATERIAL_DESCRIPTOR_SET_LAYOUT
    #else
    enum MaterialDescriptorSetBindings
    {
        // although it's weird to have the uniforms at the end (complicating renumbering), it does mean that fragment slots line up with GenericMaterialSlotID
        MaterialDescriptorSetBinding_FirstVertMaterialUniformBuffer,
        MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer = MaterialDescriptorSetBinding_FirstVertMaterialUniformBuffer + MaxMaterialUniformBuffers_Vert,
        MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture   = MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + MaxMaterialUniformBuffers_Frag,
        MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture   = MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture   + MaxMaterialCombinedImageSamplers_Vert,
        MaterialDescriptorSetBinding_FirstVertMaterialStorageBuffer = MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture   + MaxMaterialCombinedImageSamplers_Frag,
        MaterialDescriptorSetBinding_FirstFragMaterialStorageBuffer = MaterialDescriptorSetBinding_FirstVertMaterialStorageBuffer + MaxMaterialStorageBuffers_Vert,
        MaterialDescriptorSetBinding_FirstVertMaterialSampler       = MaterialDescriptorSetBinding_FirstFragMaterialStorageBuffer + MaxMaterialStorageBuffers_Frag,
        MaterialDescriptorSetBinding_FirstFragMaterialSampler       = MaterialDescriptorSetBinding_FirstVertMaterialSampler       + MaxMaterialSamplers_Vert,
    };
    #endif

    enum LightingDescriptorSetBindings
    {
        LightingDescriptorSetBinding_LightingUniforms,
        LightingDescriptorSetBinding_TiledLightIndices,
        LightingDescriptorSetBinding_TiledLights,

        num_LightingDescriptorSetBinding
    };

    enum ObjectDescriptorSetBindings
    {
        ObjectDescriptorSetBinding_ObjectMatrixUniforms,

        num_ObjectDescriptorSetBinding
    };

    static const size_t MaxViews = 4;
    VulkanMultiSlotBuffer<PerViewConstantBuffer>            m_vertGlobalUniformChain;
    VulkanMultiSlotBuffer<glm::matrix>                      m_skinningNullUniformChain;
    VulkanMultiSlotBuffer<DeviceMultiLightData>             m_lightingGlobalUniformChain;
    VulkanMultiSlotBuffer<PerObjectVertexConstantBuffer>    m_objectMatrixUniformChain;

    unsigned int m_nextObjectIndex;

    // per frame status
    int m_acquiredImageIndex;
    CommandBuffer* m_currCommandBuffer;
    CommandBuffer* m_copyCommandBuffer;
    VulkanRenderPass* m_currRenderPass;
    const VulkanPipelineStateVariantData* m_currPipeline;
    VkRect2D m_currPassViewport;
    PerFrameBuffer m_perFrameBuffer;
    
    static const size_t QueryPoolRingBufferSize = 8;
    static const size_t MaxQueries = 64;
    struct FrameQuery
    {
        VkQueryPool m_queryPool;
        const char* m_queryName[MaxQueries];
        uint32_t m_queryIndex;
    } m_frameQuery[QueryPoolRingBufferSize];
    size_t m_frameWriteIndex;
    uint64_t m_renderTime;

    struct StateCache
    {
        void Reset()
        {
            m_pipelineVariant = nullptr;
            m_material = nullptr;
        }

        const VulkanPipelineStateVariantData*   m_pipelineVariant;
        VulkanMaterial*                         m_material;
    } m_lastState;
    static const bool UseStateCaching = true;

    bool m_isRecording;

    bool m_attached;

    PassTimingVector m_passTimings;

    // funtions which act on gVulkan.m_currCommandBuffer
    void CMD_BindDescriptorSetsToCurrentPipeline(const char* name, const uint32_t firstSetIndex, const DescriptorSetChain** chains, const size_t numChains, const uint32_t* dynamicOffsets, const size_t numDynamicOffsets);
    void CMD_SetPushConstants(const PushConstants& pushConstants);
};

extern Vulkan gVulkan;
