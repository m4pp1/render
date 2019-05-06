#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanPipeline.h"
#include "RenderAPI/Vulkan/Derived/VulkanVertexLayout.h"
#include "RenderAPI/Vulkan/Derived/VulkanShaderCode.h"
#include "RenderAPI/Vulkan/Derived/VulkanRenderPass.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/SwapChain.h"
#include "RenderAPI/Vulkan/Abstractions/CommandBuffer.h"
#include "RenderAPI/Vulkan/Abstractions/DeferredDestroy.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Device.h"

std::vector<VulkanPipelineState*> VulkanPipelineState::s_allPipeline;

// TODO: something with resourceName
VulkanPipelineState::VulkanPipelineState(ResourceName resourceName, const PipelineStateSetup& pipelineStateSetup)
    : m_name(resourceName)
    , m_pipelineStateSetup(pipelineStateSetup)
{
    s_allPipeline.push_back(this);
}

VulkanPipelineState::~VulkanPipelineState()
{
    std::vector<VulkanPipelineState*>::iterator iter = std::find(s_allPipeline.begin(), s_allPipeline.end(), this);
    assert(iter != s_allPipeline.end());
    s_allPipeline.erase(iter);

    DestroyPipeline();
}

// TODO: more static functions should have static prefix, it's ace!
// although vulkan spec states a VkPipeline only needs a VkRenderPass during construction (ie. it can be deleted after),
// the underlying RenderPass itself would have to remain the same (eg. if 'final pass' changes, the pipeline is no longer valid)
void VulkanPipelineState::StaticInvalidatePipelines()
{
    for (VulkanPipelineState* pipeline : s_allPipeline)
        pipeline->DestroyPipeline();
}

VkPipeline VulkanPipelineState::Get(VulkanRenderPass* renderPass, const PipelineStateVariant& variant)
{
    VariantHashToData::iterator iter = m_pipelineMap.find(variant.m_hash);
    if (iter == m_pipelineMap.end())
    {
        VariantData data = Create(
            gVulkan.m_logicalDevice.GetDevice(),
            gVulkan.m_globalPipelineLayout,
            renderPass,
            &gVulkan.m_swapChain,
            m_pipelineStateSetup,
            variant);
        
        m_pipelineMap[variant.m_hash] = data;
        
        return data.m_vkPipeline;
    }
    else
    {
        return iter->second.m_vkPipeline;
    }
}

VulkanPipelineState::VariantData VulkanPipelineState::Create(
    VkDevice vkLogicalDevice,
    VkPipelineLayout vkPipelineLayout,
    VulkanRenderPass* renderPass,
    SwapChain* swapChain,
    const PipelineStateSetup& pipelineStateSetup,
    const PipelineStateVariant& variant)
{
    uint32_t numOutputs;
    VkRenderPass vkRenderPass = renderPass->Get(numOutputs);

    const VulkanVertexLayout* vertLayout = (const VulkanVertexLayout*)pipelineStateSetup.m_vertexLayout.get();
    /*uint32_t numOutputs = pipelineStateSetup.m_numOutputs;

    if (variant.m_numOutputs > 1) // bit weird
        numOutputs = variant.m_numOutputs;*/

    VariantData variantData;
    variantData.m_vertCode = pipelineStateSetup.m_vertexCode;
    variantData.m_fragCode = pipelineStateSetup.m_fragmentCode;

    if (variant.m_hash != PipelineStateVariant::DefaultHash())
    {
        ShaderCodeSetup fragSetup = variantData.m_fragCode->GetSetup();

        fragSetup.AddDefines(variant.m_additionalFragDefines);

        variantData.m_fragCode = std::shared_ptr<ShaderCode>(Device::Get()->Compile(fragSetup, nullptr));
    }

    std::vector<VkPipelineShaderStageCreateInfo> shaderStages;
    VkShaderModule vertShaderModule;
    VkShaderModule fragShaderModule;
    PopulateShaderStages(shaderStages, vkLogicalDevice,
        (VulkanShaderCode*)variantData.m_vertCode.get(),
        (VulkanShaderCode*)variantData.m_fragCode.get(),
        pipelineStateSetup.m_overrideLightingConfig,
        vertShaderModule, fragShaderModule);

    VkPipelineVertexInputStateCreateInfo vertexInputState = {};
    PopulateVertexInputState(vertexInputState, vertLayout);

    VkPipelineInputAssemblyStateCreateInfo inputAssembly = {};
    PopulateInputAssembly(inputAssembly, pipelineStateSetup.m_topology);

    VkPipelineViewportStateCreateInfo viewportState = {};
    PopulateViewportState(viewportState, swapChain);

    VkPipelineRasterizationStateCreateInfo rasterizationState = {};
    PopulateRasterizationState(rasterizationState, pipelineStateSetup.m_rasterization);

    VkPipelineMultisampleStateCreateInfo multisampleState = {};
    PopulateMultisampleState(multisampleState);

    VkPipelineColorBlendStateCreateInfo colourBlendState = {};
    PopulateColorBlend(colourBlendState, pipelineStateSetup.m_defaultBlend, pipelineStateSetup.m_perPassBlend, numOutputs);

    VkPipelineDepthStencilStateCreateInfo depthStencilState = {};
    PopulateDepthStencilState(depthStencilState, pipelineStateSetup.m_depthStencil);

    std::vector<VkDynamicState> dynamicStateVector;
    PopulateDynamicState(dynamicStateVector);

    VkPipelineDynamicStateCreateInfo dynamicState = {};
    dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamicState.dynamicStateCount = (uint32_t)dynamicStateVector.size();
    dynamicState.pDynamicStates = dynamicStateVector.data();

    // finally!
    VkGraphicsPipelineCreateInfo pipelineInfo = {};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pipelineInfo.stageCount = (uint32_t)shaderStages.size();
    pipelineInfo.pStages = shaderStages.data();
    pipelineInfo.pVertexInputState = &vertexInputState;
    pipelineInfo.pInputAssemblyState = &inputAssembly;
    pipelineInfo.pViewportState = &viewportState;
    pipelineInfo.pRasterizationState = &rasterizationState;
    pipelineInfo.pMultisampleState = &multisampleState;
    pipelineInfo.pDepthStencilState = &depthStencilState;
    pipelineInfo.pColorBlendState = &colourBlendState;
    pipelineInfo.pDynamicState = &dynamicState; // Optional

    pipelineInfo.layout = vkPipelineLayout; // reference our layout

    pipelineInfo.renderPass = vkRenderPass; // reference our pass
    pipelineInfo.subpass = 0; // sub-pass this will be used in

    pipelineInfo.basePipelineHandle = VK_NULL_HANDLE; // Optional (used for deriving new pipelines from existing ones)
    pipelineInfo.basePipelineIndex = -1; // Optional (alternate mechanism, by index)

#ifdef VK_REFLECTION
    {
        std::vector<SpvReflectInterfaceVariable*> inputAttributes;
        ((VulkanShaderCode*)variantData.m_vertCode.get())->GatherInputAttributes(inputAttributes);

        for (const VkVertexInputAttributeDescription& findAttr : vertLayout->m_inputAttributeDescriptions)
        {
            bool found = false;
            for (const SpvReflectInterfaceVariable* var : inputAttributes)
            {
                if (var->location == findAttr.location)
                {
                    found = true;
                    break;
                }
            }

            if (!found)
            {
                uint32_t semanticIndex;
                const char* semanticName = VulkanVertexLayout::GetName(findAttr.location, semanticIndex);

                assertm(false, "vertex layout contains data for %s%d which is not consumed by vertex shader", semanticName, semanticIndex);
            }
        }
    }
#endif

    VK_CHECK(vkCreateGraphicsPipelines(vkLogicalDevice, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &variantData.m_vkPipeline)); // second param is pipeline cache
    return variantData;
}

void VulkanPipelineState::DestroyPipeline()
{
    for(const std::pair<PipelineStateVariant::HashType, VariantData>& pair : m_pipelineMap)
        DeferredDestroy::Destroy(pair.second.m_vkPipeline);

    m_pipelineMap.clear();
}

void VulkanPipelineState::PopulateShaderStages(
    std::vector<VkPipelineShaderStageCreateInfo>& shaderStages,
    VkDevice vkLogicalDevice,
    const VulkanShaderCode* vertexCode,
    const VulkanShaderCode* fragmentCode,
    const LightingConfig* overrideLightingConfig,
    VkShaderModule& vertShaderModule,
    VkShaderModule& fragShaderModule)
{
    VkPipelineShaderStageCreateInfo vertShaderStageInfo = {};
    vertShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    vertShaderStageInfo.stage = VK_SHADER_STAGE_VERTEX_BIT;
    vertShaderStageInfo.module = vertexCode->m_vkShaderModule;
    vertShaderStageInfo.pName = "main";

    VkPipelineShaderStageCreateInfo fragShaderStageInfo = {};
    fragShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    fragShaderStageInfo.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    fragShaderStageInfo.module = fragmentCode->m_vkShaderModule;
    fragShaderStageInfo.pName = "main";

    shaderStages.push_back(vertShaderStageInfo);
    shaderStages.push_back(fragShaderStageInfo);
}

void VulkanPipelineState::PopulateVertexInputState(VkPipelineVertexInputStateCreateInfo& vertexInputState, const VertexLayout* vertexLayout)
{
    VulkanVertexLayout* deviceVertexLayout = (VulkanVertexLayout*)vertexLayout;

    vertexInputState = deviceVertexLayout->m_createInfo;
}

void VulkanPipelineState::PopulateInputAssembly(VkPipelineInputAssemblyStateCreateInfo& inputAssembly, const DeviceTopology topology)
{
    inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    switch (topology)
    {
    case DeviceTopology_TriList:
        inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        break;
    case DeviceTopology_TriStrip:
        inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
        break;
    default:
        assert(false);
    }

    inputAssembly.primitiveRestartEnable = VK_FALSE; // for strips, if set to VK_TRUE, then can use -1 to separate strips
}

void VulkanPipelineState::PopulateViewportState(VkPipelineViewportStateCreateInfo& viewportState, SwapChain* swapChain)
{
    // this will be dynamic, so just pass counts
    viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewportState.viewportCount = 1;
    viewportState.pViewports = nullptr;
    viewportState.scissorCount = 1;
    viewportState.pScissors = nullptr;
}

void VulkanPipelineState::PopulateRasterizationState(VkPipelineRasterizationStateCreateInfo& rasterizationState, const RasteriserStateSetup& rasterizationSetup)
{
    rasterizationState.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterizationState.depthClampEnable = VK_FALSE; // set to VK_TRUE clamp, rather than clip fragments (weird. needs ? feature)
    rasterizationState.rasterizerDiscardEnable = VK_FALSE; // set to VK_TRUE to skip raterisation

    rasterizationState.polygonMode = VK_POLYGON_MODE_FILL; // VK_POLYGON_MODE_LINE for wireframe (needs wideLines)
    rasterizationState.lineWidth = 1.0f;

    if (rasterizationSetup.m_cullMode == CullMode_None)
    {
        rasterizationState.cullMode = VK_CULL_MODE_NONE;
        rasterizationState.frontFace = VK_FRONT_FACE_CLOCKWISE;
    }
    else if (rasterizationSetup.m_cullMode == CullMode_Front)
    {
        rasterizationState.cullMode = VK_CULL_MODE_FRONT_BIT;
        rasterizationState.frontFace = VK_FRONT_FACE_CLOCKWISE;
    }
    else
    {
        rasterizationState.cullMode = VK_CULL_MODE_BACK_BIT;
        rasterizationState.frontFace = VK_FRONT_FACE_CLOCKWISE;
    }

    rasterizationState.depthBiasEnable = VK_FALSE;
    rasterizationState.depthBiasConstantFactor = 0.0f; // Optional
    rasterizationState.depthBiasClamp = 0.0f; // Optional
    rasterizationState.depthBiasSlopeFactor = 0.0f; // Optional
}

void VulkanPipelineState::PopulateMultisampleState(VkPipelineMultisampleStateCreateInfo& multisampling)
{
    multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisampling.sampleShadingEnable = VK_FALSE;
    multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    multisampling.minSampleShading = 1.0f; // Optional
    multisampling.pSampleMask = nullptr; // Optional
    multisampling.alphaToCoverageEnable = VK_FALSE; // Optional
    multisampling.alphaToOneEnable = VK_FALSE; // Optional
}

void VulkanPipelineState::PopulateColorBlend(VkPipelineColorBlendStateCreateInfo& colourBlending, const BlendStateSetup& defaultBlend, std::vector<BlendStateSetup> perPassBlend, const uint32_t numOutputs)
{
    m_colorBlendAttachment.clear();

    if (perPassBlend.size())
        assert(perPassBlend.size() == numOutputs); // tbh this isn't essential, was just a sanity check

    for (size_t i = 0; i < numOutputs; ++i)
    {
        VkPipelineColorBlendAttachmentState colorBlendAttachment = {};
        BlendStateSetup blend = perPassBlend.size() ? perPassBlend[i] : defaultBlend;

        colorBlendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        colorBlendAttachment.blendEnable = blend.AlphaBlend || blend.AdditiveBlend;

        if (blend.AlphaBlend)
        {
            colorBlendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
            colorBlendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            colorBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
            colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;    // dx: zero?
            colorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;   // dx: one?
            colorBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;
        }
        else if (blend.AdditiveBlend)
        {
            colorBlendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
            colorBlendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
            colorBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
            colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;    // dx: zero?
            colorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;   // dx: one?
            colorBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;
        }
        else
        {
            colorBlendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
            colorBlendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ZERO;
            colorBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
            colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            colorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
            colorBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;
        }

        m_colorBlendAttachment.push_back(colorBlendAttachment);
    }

    colourBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    colourBlending.logicOpEnable = VK_FALSE;
    colourBlending.logicOp = VK_LOGIC_OP_COPY; // Optional
    colourBlending.attachmentCount = (uint32_t)m_colorBlendAttachment.size();
    colourBlending.pAttachments = &m_colorBlendAttachment[0];
    colourBlending.blendConstants[0] = 1.0f; // Optional
    colourBlending.blendConstants[1] = 1.0f; // Optional
    colourBlending.blendConstants[2] = 1.0f; // Optional
    colourBlending.blendConstants[3] = 1.0f; // Optional
}

void VulkanPipelineState::PopulateDepthStencilState(VkPipelineDepthStencilStateCreateInfo& depthStencil, const DepthStencilStateSetup& depthStencilSetup)
{
    depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    depthStencil.depthTestEnable = VK_TRUE;
    depthStencil.depthWriteEnable = VK_TRUE;
    depthStencil.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;

    depthStencil.depthBoundsTestEnable = VK_FALSE;
    depthStencil.minDepthBounds = 0.0f; // Optional
    depthStencil.maxDepthBounds = 1.0f; // Optional

    depthStencil.stencilTestEnable = VK_FALSE;
    depthStencil.front = {}; // Optional
    depthStencil.back = {}; // Optional
}

void VulkanPipelineState::PopulateDynamicState(std::vector<VkDynamicState>& dynamicState)
{
    dynamicState.push_back(VK_DYNAMIC_STATE_VIEWPORT);
    dynamicState.push_back(VK_DYNAMIC_STATE_SCISSOR);
}
