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
    ShaderCodeSetup m_vertSetup, m_fragSetup;
    PipelineStateVariant m_variantData;
#endif

    std::shared_ptr<const ShaderCode> m_code[num_ShaderType];
    VkPipeline m_vkPipeline;

    // dynamic descriptor sets
    DescriptorSetLayout* m_descriptorSetLayout;
    PipelineLayout m_pipelineLayout;

    // debug only: gVulkan.m_currPipeline just holds a variant pointer, useful to work back to the pipeline which has a name
    const class VulkanPipelineState* m_owner;
    class VulkanRenderPass* m_refRenderPass;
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
        VulkanRenderPass* renderPass,
        SwapChain* swapChain,
        const PipelineStateSetup& pipelineStateSetup,
        const PipelineStateVariant& variant,
        PipelineStateVariantStack::HashType variantHash) const;

    u32 PopulateVariantDataFromReflectedCode(
        VulkanPipelineStateVariantData& variantData,
        std::shared_ptr<const ShaderCode> unoptimisedCode[num_ShaderType],
        const PipelineStateVariantStack::HashType& variantHash) const;

    void PopulateShaderStages(
        std::vector<VkPipelineShaderStageCreateInfo>& shaderStages,
        VkDevice vkLogicalDevice,
        const VulkanShaderCode* vertexCode,
        const VulkanShaderCode* fragmentCode) const;

    void PopulateVertexInputState(VkPipelineVertexInputStateCreateInfo& vertexInputState, const VulkanVertexLayout* vertexLayout) const;
    void PopulateInputAssembly(VkPipelineInputAssemblyStateCreateInfo& inputAssembly, const DeviceTopology topology) const;
    void PopulateViewportState(VkPipelineViewportStateCreateInfo& viewportState, SwapChain* swapChain) const;
    void PopulateRasterizationState(VkPipelineRasterizationStateCreateInfo& rasterizationState, const RasteriserStateSetup& rasterizationSetup, const PipelineStateVariant& variant) const;
    void PopulateMultisampleState(VkPipelineMultisampleStateCreateInfo& multisampling) const;
    void PopulateColorBlend(VkPipelineColorBlendStateCreateInfo& colourBlending, const BlendStateSetup& defaultBlend, std::vector<BlendStateSetup> perPassBlend, const uint32_t numOutputs) const;
    void PopulateDepthStencilState(VkPipelineDepthStencilStateCreateInfo& depthStencil, const DepthStencilStateSetup& depthStencilSetup, const PipelineStateVariant& variant) const;
    void PopulateDynamicState(std::vector<VkDynamicState>& dynamicState) const;

private:
    static std::vector<VulkanPipelineState*> s_allPipeline;

    void CreateReflectionVariant() const;
    void DestroyPipeline(/*const bool retainDefaultHash*/);

    ResourceName m_name;
    PipelineStateSetup m_pipelineStateSetup;

    typedef std::map<PipelineStateVariantStack::HashType, VulkanPipelineStateVariantData> VariantHashToData;
    mutable VariantHashToData m_pipelineMap;

    // TODO: move these into a temp struct or something
    // they only exist to avoid references to dead stack objects
    mutable std::vector<VkPipelineColorBlendAttachmentState> m_colorBlendAttachment;
};
