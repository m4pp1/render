#pragma once
#include "stdafx.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"
#include "RenderAPI/Vulkan/Abstractions/VulkanCommon.h"

class LogicalDevice;
class SwapChain;
class VulkanVertexLayout;

#define DEBUG_PIPELINE_VARIANT_KEEPS_SHADER_CODE_SETUP

// strictly we only need to keep this for all shaders for BindValidator()
struct VulkanPipelineStateVariantData
{
#ifdef DEBUG_PIPELINE_VARIANT_KEEPS_SHADER_CODE_SETUP
    VulkanPipelineStateVariantData() 
        : m_vertSetup(ShaderCodeSetup::SekritCode)
        , m_fragSetup(ShaderCodeSetup::SekritCode)
    {}
    ShaderCodeSetup m_vertSetup, m_fragSetup;
    PipelineStateVariant m_variantData;
#endif

    std::shared_ptr<const ShaderCode> m_code[num_ShaderType];
    VkPipeline m_vkPipeline;
};

class VulkanPipelineState : public PipelineState
{
public:
    VulkanPipelineState(ResourceName resourceName, const PipelineStateSetup& pipelineStateSetup);

    static void StaticInvalidatePipelines();

    const VulkanPipelineStateVariantData* Get(VulkanRenderPass* renderPass, const PipelineStateVariantStack& variantStack); // mutable?
    const VulkanPipelineStateVariantData* GetReflectionVariant() const;

private:
    ~VulkanPipelineState();

    VulkanPipelineStateVariantData Create(
        VkDevice vkLogicalDevice,
        VkPipelineLayout vkPipelineLayout,
        VulkanRenderPass* renderPass,
        SwapChain* swapChain,
        const PipelineStateSetup& pipelineStateSetup,
        const PipelineStateVariant& variant);

    void PopulateShaderStages(
        std::vector<VkPipelineShaderStageCreateInfo>& shaderStages,
        VkDevice vkLogicalDevice,
        const VulkanShaderCode* vertexCode,
        const VulkanShaderCode* fragmentCode,
        const LightingConfig* overrideLightingConfig,
        VkShaderModule& vertShaderModule,
        VkShaderModule& fragShaderModule);

    void PopulateVertexInputState(VkPipelineVertexInputStateCreateInfo& vertexInputState, const VulkanVertexLayout* vertexLayout);
    void PopulateInputAssembly(VkPipelineInputAssemblyStateCreateInfo& inputAssembly, const DeviceTopology topology);
    void PopulateViewportState(VkPipelineViewportStateCreateInfo& viewportState, SwapChain* swapChain);
    void PopulateRasterizationState(VkPipelineRasterizationStateCreateInfo& rasterizationState, const RasteriserStateSetup& rasterizationSetup, const PipelineStateVariant& variant);
    void PopulateMultisampleState(VkPipelineMultisampleStateCreateInfo& multisampling);
    void PopulateColorBlend(VkPipelineColorBlendStateCreateInfo& colourBlending, const BlendStateSetup& defaultBlend, std::vector<BlendStateSetup> perPassBlend, const uint32_t numOutputs);
    void PopulateDepthStencilState(VkPipelineDepthStencilStateCreateInfo& depthStencil, const DepthStencilStateSetup& depthStencilSetup, const PipelineStateVariant& variant);
    void PopulateDynamicState(std::vector<VkDynamicState>& dynamicState);

private:
    static std::vector<VulkanPipelineState*> s_allPipeline;

    void DestroyPipeline();

    ResourceName m_name;
    PipelineStateSetup m_pipelineStateSetup;

    typedef std::map<PipelineStateVariantStack::HashType, VulkanPipelineStateVariantData> VariantHashToData;
    VariantHashToData m_pipelineMap;

    // TODO: move these into a temp struct or something
    // they only exist to avoid references to dead stack objects
    std::vector<VkPipelineColorBlendAttachmentState> m_colorBlendAttachment;
};
