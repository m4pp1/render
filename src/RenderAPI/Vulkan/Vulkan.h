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
#include "RenderAPI/Vulkan/Util/UniformBufferChain.h"
#include "RenderAPI/Core/Light/DeviceLight.h"
#include "RenderAPI/DeviceTypes.h"
#include <glm/glm.hpp>

class Device;
class VulkanTexture;
class VulkanMaterial;
class VulkanRenderPass;
class VulkanShaderCode;
struct VulkanPipelineStateVariantData;

struct Vulkan
{
    Vulkan()
        : m_hWnd(nullptr)
        , m_frameBufferResized(false)
        , m_currCommandBuffer(nullptr)
        , m_mappedObjectData(nullptr)
    {

    }

    void Init(HWND hWnd);
    void PostInit();
    void Wait();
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

    void InitCommandBuffers();
    void DoneCommandBuffers();
    void BeginCopyCommandBuffer();
    void BeginMainCommandBuffer();
    void EndCopyCommandBuffer();
    void EndMainCommandBuffer();

    void PFB_Init();
    void PFB_Done();
    void PFB_BeginFrame();
    void* PFB_Alloc(const size_t dataSize);
    void PFB_CopyToBuffer(void* pfb, const size_t dataSize, Buffer& destBuffer);
    void PFB_EndFrame();

    void MatrixBeginFrame(CommandBuffer* commandBuffer);
    void MatrixEndFrame(CommandBuffer* commandBuffer);

    void BeginFrame();
    void Present(bool isQuitting);

    void InitFunctionPointers();

    void MarkerBegin(const char* text, CommandBuffer* commandBuffer = nullptr);
    void MarkerEnd(CommandBuffer* commandBuffer = nullptr);

    void SetObjectName(VkDebugReportObjectTypeEXT objectType, uint64_t object, const char* name);

    void RecreateTexture(VulkanTexture* texture, uint32_t newWidth, uint32_t newHeight);

    size_t GetBytesPerPixel(VkFormat format) const;

    // static data
    Instance            m_instance;
    WindowSurface       m_windowSurface;
    VkPhysicalDevice    m_foundPhysicalDevice;
    LogicalDevice       m_logicalDevice;
    SwapChain           m_swapChain;

    // probably try and avoid this as it's a bit mad
    Device* g_device;

    // dynamic data
    PFN_vkCmdDebugMarkerBeginEXT m_markerBeginFunc;
    PFN_vkCmdDebugMarkerEndEXT m_markerEndFunc;

    CommandPool* m_mainCommandPool;
    CommandPool* m_tempCommandPool;
    CommandBuffer* m_tempCommandBuffer;

    PipelineLayout m_globalPipelineLayout;

    static const int MaxSkinnedObjects = 256;

    static const int MaxMaterials = 256;

    static const int MaxMaterialUniformBuffers_Vert = 6;
    static const int MaxMaterialUniformBuffers_Frag = 6;
    static const int MaxMaterialUniformBuffers_Total = MaxMaterialUniformBuffers_Vert + MaxMaterialUniformBuffers_Frag;

    static const int MaxMaterialSamplers_Vert = 8;
    static const int MaxMaterialSamplers_Frag = 8;
    static const int MaxMaterialSamplers_Total = MaxMaterialSamplers_Vert + MaxMaterialSamplers_Frag;

    HWND m_hWnd;
    bool m_frameBufferResized;

    // TODO: is there any point in trying to reflect LightData and LightingUniforms from the shader to generated headers? << dx11 portable?

    static const int MaxObjectsPerScene = 256;
    struct PerObjectData
    {
        glm::mat4 model;
        glm::mat4 modelView;
        glm::mat4 modelViewProj;
    };
    static const size_t TotalPerObjectDataSize = sizeof(PerObjectData) * MaxObjectsPerScene;

    static const size_t MaxBoneMatrices = 65536 / sizeof(DirectX::XMMATRIX);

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
            DirectX::XMMATRIX   matrix;
            DeviceLight         light;
        } m_singleLight;
    };

    //
    enum DescriptorSets
    {
        DescriptorSet_Global,
        DescriptorSet_Material,
        DescriptorSet_Lighting,
        num_DefaultDescriptorSet,

        DescriptorSet_Skinning = num_DefaultDescriptorSet,
        DescriptorSet_Misc,

        num_DescriptorSet
    };
    DescriptorSetLayout m_descriptorSetLayout[num_DescriptorSet];
    DescriptorPool m_descriptorPool[num_DescriptorSet];
    DescriptorSetChain m_globalDescriptorSetChain, m_lightingDescriptorSetChain, m_miscDescriptorSetChain;

    enum GlobalDescriptorSetBindings
    {
        GlobalDescriptorSetBinding_VertGlobalUniforms, // view & proj
        GlobalDescriptorSetBinding_ObjectMatrixUniforms,

        num_GlobalDescriptorSetBinding
    };

    enum SkinningDescriptorSetBindings
    {
        SkinningDescriptorSetBindings_BoneMatrices,
    };

    enum MiscDescriptorSetBindings // TODO: possibly these could go in Global, or Lighting, or maybe BoneMatrices comes into here. we'll see how this pans out
    {
        MiscDescriptorSetBindings_DeferredLightIndex,
        MiscDescriptorSetBindings_DeferredLights,
    };

    enum MaterialDescriptorSetBindings
    {
        // although it's weird to have the uniforms at the end (complicating renumbering), it does mean that fragment slots line up with GenericMaterialSlotID
        MaterialDescriptorSetBinding_FirstVertMaterialUniformBuffer,
        MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer = MaterialDescriptorSetBinding_FirstVertMaterialUniformBuffer + MaxMaterialUniformBuffers_Vert,
        MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture   = MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + MaxMaterialUniformBuffers_Frag,
        MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture   = MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture   + MaxMaterialSamplers_Vert,
    };

    enum LightingDescriptorSetBindings
    {
        LightingDescriptorSetBinding_LightingUniforms,

        num_LightingDescriptorSetBinding
    };

    static const size_t MaxViews = 4;
    TypedUniformBufferChain<PerViewConstantBuffer, MaxViews> m_vertGlobalUniformChain;
    TypedUniformBufferChain<DirectX::XMMATRIX, MaxViews> m_skinningNullUniformChain;
    TypedUniformBufferChain<DeviceMultiLightData, MaxViews> m_lightingGlobalUniformChain; // needs MaxViews*64 if VULKAN_USE_SINGLE_LIGHT_PUSH_CONSTANTS disabled
    UniformBufferChain m_objectMatrixUniformChain;
    std::vector<Buffer> m_perFrame;

    unsigned int m_nextObjectIndex;
    PerObjectData* m_mappedObjectData;

    // per frame status
    int m_acquiredImageIndex;
    CommandBuffer* m_currCommandBuffer;
    CommandBuffer* m_copyCommandBuffer;
    VulkanRenderPass* m_currRenderPass;
    const VulkanPipelineStateVariantData* m_currPipeline;
    VkRect2D m_currPassViewport;
    BYTE* m_pfbStart;
    BYTE* m_pfbWrite;
    BYTE* m_pfbEnd;

    bool m_isRecording;

    bool m_attached;

    // funtions which act on gVulkan.m_currCommandBuffer
    void CMD_BindDescriptorSetsToCurrentPipeline(const char* name, const uint32_t firstSetIndex, const DescriptorSetChain** chains, const size_t numChains, std::vector<uint32_t>& dynamicOffsets);
    void CMD_SetPushConstants(const PushConstants& pushConstants);
    void CMD_QueueFrameUploadTo(const BYTE* dataSrc, const size_t dataSize, Buffer& destBuffer);
};

extern Vulkan gVulkan;
