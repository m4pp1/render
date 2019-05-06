#include "stdafx.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Base/State/RasteriserState.h"
#include "RenderAPI/Base/State/DepthStencilState.h"
#include "RenderAPI/Base/State/BlendState.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"
#include "RenderAPI/Vulkan/Abstractions/VulkanCommon.h"

class LogicalDevice;
class SwapChain;

class VulkanPipelineState : public PipelineState
{
public:
    VulkanPipelineState(ResourceName resourceName, const PipelineStateSetup& pipelineStateSetup);
    ~VulkanPipelineState();

    static void StaticInvalidatePipelines();

    void PopulateDebugVars(Vulkan::PipelineDebugVars& debugVars) const // TODO: this is probably wrong now we have variants
    {
        debugVars.m_vertShaderCode = (VulkanShaderCode*)m_pipelineStateSetup.m_vertexCode.get();
        debugVars.m_fragShaderCode = (VulkanShaderCode*)m_pipelineStateSetup.m_fragmentCode.get();
    }

    VkPipeline Get(VulkanRenderPass* renderPass, const PipelineStateVariant& variant); // mutable?

private:
    struct VariantData
    {
        std::shared_ptr<const ShaderCode> m_vertCode;
        std::shared_ptr<const ShaderCode> m_fragCode;
        VkPipeline m_vkPipeline;
    };

    VariantData Create(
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

    void PopulateVertexInputState(VkPipelineVertexInputStateCreateInfo& vertexInputState, const VertexLayout* vertexLayout);
    void PopulateInputAssembly(VkPipelineInputAssemblyStateCreateInfo& inputAssembly, const DeviceTopology topology);
    void PopulateViewportState(VkPipelineViewportStateCreateInfo& viewportState, SwapChain* swapChain);
    void PopulateRasterizationState(VkPipelineRasterizationStateCreateInfo& rasterizationState, const RasteriserStateSetup& rasterizationSetup);
    void PopulateMultisampleState(VkPipelineMultisampleStateCreateInfo& multisampling);
    void PopulateColorBlend(VkPipelineColorBlendStateCreateInfo& colourBlending, const BlendStateSetup& defaultBlend, std::vector<BlendStateSetup> perPassBlend, const uint32_t numOutputs);
    void PopulateDepthStencilState(VkPipelineDepthStencilStateCreateInfo& depthStencil, const DepthStencilStateSetup& depthStencilSetup);
    void PopulateDynamicState(std::vector<VkDynamicState>& dynamicState);

private:
    static std::vector<VulkanPipelineState*> s_allPipeline;

    void DestroyPipeline();

    ResourceName m_name;
    PipelineStateSetup m_pipelineStateSetup;

    typedef std::map<PipelineStateVariant::HashType, VariantData> VariantHashToData;
    VariantHashToData m_pipelineMap;

    // TODO: move these into a temp struct or something
    // they only exist to avoid references to dead stack objects
    std::vector<VkPipelineColorBlendAttachmentState> m_colorBlendAttachment;
};
