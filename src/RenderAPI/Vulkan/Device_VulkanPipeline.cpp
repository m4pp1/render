#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Base/State/RasteriserState.h"
#include "RenderAPI/Base/State/DepthStencilState.h"
#include "RenderAPI/Base/State/BlendState.h"
#include "System/FileSystem.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/SwapChain.h"
#include "RenderAPI/Vulkan/Abstractions/CommandBuffer.h"
#include "RenderAPI/Vulkan/DeviceTypes/VulkanVertexLayout.h"
#include "RenderAPI/Vulkan/DeviceTypes/VulkanShaderCode.h"

class VulkanPipelineState : public PipelineState
{
public:
	VulkanPipelineState(
		VkDevice vkLogicalDevice,
        ResourceName resourceName, // TODO: something with this
		VkPipelineLayout vkPipelineLayout,
		VkRenderPass vkRenderPass,
		SwapChain* swapChain,
        VulkanShaderCode* vertexCode,
        VulkanShaderCode* fragmentCode,
		const LightingConfig* overrideLightingConfig,
		const VertexLayout* vertexLayout,
		const Device::Topology topology,
		const RasteriserStateSetup& rasterizationSetup,
		const DepthStencilStateSetup& depthStencilSetup,
		const BlendStateSetup& blendSetup)
	{
		VkShaderModule vertShaderModule;
		VkShaderModule fragShaderModule;

		std::vector<VkPipelineShaderStageCreateInfo> shaderStages;
		PopulateShaderStages(shaderStages, vkLogicalDevice, vertexCode, fragmentCode, overrideLightingConfig, vertShaderModule, fragShaderModule);

		VkPipelineVertexInputStateCreateInfo vertexInputState = {};
		PopulateVertexInputState(vertexInputState, vertexLayout);

		VkPipelineInputAssemblyStateCreateInfo inputAssembly = {};
		PopulateInputAssembly(inputAssembly, topology);

		VkPipelineViewportStateCreateInfo viewportState = {};
		PopulateViewportState(viewportState, swapChain);

		VkPipelineRasterizationStateCreateInfo rasterizationState = {};
		PopulateRasterizationState(rasterizationState, rasterizationSetup);

		VkPipelineMultisampleStateCreateInfo multisampleState = {};
		PopulateMultisampleState(multisampleState);

		VkPipelineColorBlendStateCreateInfo colourBlendState = {};
		PopulateColorBlend(colourBlendState, blendSetup);

		VkPipelineDepthStencilStateCreateInfo depthStencilState = {};
		PopulateDepthStencilState(depthStencilState, depthStencilSetup);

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
		pipelineInfo.pDynamicState = nullptr; // Optional

		pipelineInfo.layout = vkPipelineLayout; // reference our layout

		pipelineInfo.renderPass = vkRenderPass; // reference our pass
		pipelineInfo.subpass = 0; // sub-pass this will be used in

		pipelineInfo.basePipelineHandle = VK_NULL_HANDLE; // Optional (used for deriving new pipelines from existing ones)
		pipelineInfo.basePipelineIndex = -1; // Optional (alternate mechanism, by index)

		VK_CHECK(vkCreateGraphicsPipelines(vkLogicalDevice, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &m_graphicsPipeline)); // second param is pipeline cache
	}

	~VulkanPipelineState()
	{
		vkDestroyPipeline(Device::sm_device->m_logicalDevice->GetDevice(), m_graphicsPipeline, nullptr);
	}

	VkPipeline Get() const { return m_graphicsPipeline; }

private:
	void PopulateShaderStages(
		std::vector<VkPipelineShaderStageCreateInfo>& shaderStages,
		VkDevice vkLogicalDevice,
        VulkanShaderCode* vertexCode,
        VulkanShaderCode* fragmentCode,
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

	void PopulateVertexInputState(
		VkPipelineVertexInputStateCreateInfo& vertexInputState,
		const VertexLayout* vertexLayout)
	{
        VulkanVertexLayout* deviceVertexLayout = (VulkanVertexLayout*)vertexLayout;

        vertexInputState = deviceVertexLayout->m_createInfo;
	}

	void PopulateInputAssembly(
		VkPipelineInputAssemblyStateCreateInfo& inputAssembly,
		const Device::Topology topology)
	{
		inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
		inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST; // clearly other topologies are available
		inputAssembly.primitiveRestartEnable = VK_FALSE; // for strips, if set to VK_TRUE, then can use -1 to separate strips
	}

	void PopulateViewportState(
		VkPipelineViewportStateCreateInfo& viewportState,
		SwapChain* swapChain)
	{
		m_viewport = {};
		m_viewport.x = 0.0f;
		m_viewport.y = 0.0f;
		m_viewport.width = (float)swapChain->GetExtent().width;
		m_viewport.height = (float)swapChain->GetExtent().height;
		m_viewport.minDepth = 0.0f;
		m_viewport.maxDepth = 1.0f;

		m_scissor = {}; // nb. we can override scissor (for deferred lighting), and some other pipeline properties
		m_scissor.offset = { 0, 0 };
		m_scissor.extent = swapChain->GetExtent();

		viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
		viewportState.viewportCount = 1;
		viewportState.pViewports = &m_viewport;
		viewportState.scissorCount = 1;
		viewportState.pScissors = &m_scissor;
	}

	void PopulateRasterizationState(
		VkPipelineRasterizationStateCreateInfo& rasterizationState,
		const RasteriserStateSetup& rasterizationSetup)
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
        else
        {
            // TODO: CullMode_Back
            rasterizationState.cullMode = VK_CULL_MODE_BACK_BIT;
            rasterizationState.frontFace = VK_FRONT_FACE_CLOCKWISE;
        }

		rasterizationState.depthBiasEnable = VK_FALSE;
		rasterizationState.depthBiasConstantFactor = 0.0f; // Optional
		rasterizationState.depthBiasClamp = 0.0f; // Optional
		rasterizationState.depthBiasSlopeFactor = 0.0f; // Optional
	}

	void PopulateMultisampleState(VkPipelineMultisampleStateCreateInfo& multisampling)
	{
		multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
		multisampling.sampleShadingEnable = VK_FALSE;
		multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
		multisampling.minSampleShading = 1.0f; // Optional
		multisampling.pSampleMask = nullptr; // Optional
		multisampling.alphaToCoverageEnable = VK_FALSE; // Optional
		multisampling.alphaToOneEnable = VK_FALSE; // Optional
	}
	
	void PopulateColorBlend(
		VkPipelineColorBlendStateCreateInfo& colourBlending,
		const BlendStateSetup& blend)
	{
		m_colorBlendAttachment = {};
		m_colorBlendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
		m_colorBlendAttachment.blendEnable = blend.AlphaBlend || blend.AdditiveBlend;

        if (blend.AlphaBlend)
        {
            m_colorBlendAttachment.srcColorBlendFactor =    VK_BLEND_FACTOR_SRC_ALPHA;
            m_colorBlendAttachment.dstColorBlendFactor =    VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            m_colorBlendAttachment.colorBlendOp =           VK_BLEND_OP_ADD;
            m_colorBlendAttachment.srcAlphaBlendFactor =    VK_BLEND_FACTOR_ONE;    // dx: zero?
            m_colorBlendAttachment.dstAlphaBlendFactor =    VK_BLEND_FACTOR_ZERO;   // dx: one?
            m_colorBlendAttachment.alphaBlendOp =           VK_BLEND_OP_ADD;
        }
        else if (blend.AdditiveBlend)
        {
            m_colorBlendAttachment.srcColorBlendFactor =    VK_BLEND_FACTOR_ONE;
            m_colorBlendAttachment.dstColorBlendFactor =    VK_BLEND_FACTOR_ONE;
            m_colorBlendAttachment.colorBlendOp =           VK_BLEND_OP_ADD;
            m_colorBlendAttachment.srcAlphaBlendFactor =    VK_BLEND_FACTOR_ONE;    // dx: zero?
            m_colorBlendAttachment.dstAlphaBlendFactor =    VK_BLEND_FACTOR_ZERO;   // dx: one?
            m_colorBlendAttachment.alphaBlendOp =           VK_BLEND_OP_ADD;
        }
        else
        {
            m_colorBlendAttachment.srcColorBlendFactor =    VK_BLEND_FACTOR_ONE;
            m_colorBlendAttachment.dstColorBlendFactor =    VK_BLEND_FACTOR_ZERO;
            m_colorBlendAttachment.colorBlendOp =           VK_BLEND_OP_ADD;
            m_colorBlendAttachment.srcAlphaBlendFactor =    VK_BLEND_FACTOR_ONE;
            m_colorBlendAttachment.dstAlphaBlendFactor =    VK_BLEND_FACTOR_ZERO;
            m_colorBlendAttachment.alphaBlendOp =           VK_BLEND_OP_ADD;
        }

		colourBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
		colourBlending.logicOpEnable = VK_FALSE;
		colourBlending.logicOp = VK_LOGIC_OP_COPY; // Optional
		colourBlending.attachmentCount = 1;
		colourBlending.pAttachments = &m_colorBlendAttachment;
		colourBlending.blendConstants[0] = 1.0f; // Optional
		colourBlending.blendConstants[1] = 1.0f; // Optional
		colourBlending.blendConstants[2] = 1.0f; // Optional
		colourBlending.blendConstants[3] = 1.0f; // Optional
	}

	void PopulateDepthStencilState(
		VkPipelineDepthStencilStateCreateInfo& depthStencil,
		const DepthStencilStateSetup& depthStencilSetup)
	{
		depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
		depthStencil.depthTestEnable = VK_TRUE;
		depthStencil.depthWriteEnable = VK_TRUE;
		depthStencil.depthCompareOp = VK_COMPARE_OP_LESS;

		depthStencil.depthBoundsTestEnable = VK_FALSE;
		depthStencil.minDepthBounds = 0.0f; // Optional
		depthStencil.maxDepthBounds = 1.0f; // Optional

		depthStencil.stencilTestEnable = VK_FALSE;
		depthStencil.front = {}; // Optional
		depthStencil.back = {}; // Optional
	}

	void PopulateDynamicState(std::vector<VkDynamicState>& dynamicState)
	{
		dynamicState.push_back(VK_DYNAMIC_STATE_VIEWPORT);
		dynamicState.push_back(VK_DYNAMIC_STATE_LINE_WIDTH);
	}

	VkPipeline m_graphicsPipeline;

	// TODO: move these into a temp struct or something
	// they only exist to avoid references to dead stack objects
	VkViewport m_viewport;
	VkRect2D m_scissor;
	VkPipelineColorBlendAttachmentState m_colorBlendAttachment;
};

ShaderCode* Device::Compile(const ShaderCodeSetup& setup, LightingConfig* overrideLightingConfig, bool assertOnError)
{
    LightingConfig& lightingConfig = overrideLightingConfig ? *overrideLightingConfig : m_lightingConfig;
    ShaderDefineVector engineDefines;

    if (setup.HasDefine("LIGHTING"))
    {
        // apply engine-wide defines
        #ifdef DEFERRED_LIGHTING
        if (setup.HasDefine("PREVENT_DEFERRED_LIGHTING"))
        ; // workaround for ResourceParams::LoadFlags_ForceTransparent
        else
        AddShaderDefineToVector(engineDefines, "DEFERRED_LIGHTING", "1");
        #endif

        #ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
        AddShaderDefineToVector(engineDefines, "DEFERRED_LIGHTING_DEBUG_POS_BUFFER", "1");
        #endif

        #ifdef DEFERRED_LIGHTING_FLOAT_NORMALS
        AddShaderDefineToVector(engineDefines, "DEFERRED_LIGHTING_FLOAT_NORMALS", "1");
        #endif

        for (unsigned int i = 0, mask = 1; i < lightingConfig.m_numLights; ++i, mask <<= 1)
        {
            std::string define;
            define.append("APPLY_LIGHT_");

            if (lightingConfig.m_lightFlagsPoint & mask)
            define.append("POS_");
            else
            define.append("DIR_");

            char index[2];
            index[0] = '0' + i;
            index[1] = 0;
            assert(index[0] <= '9');
            define.append(index);

            AddShaderDefineToVector(engineDefines, define, "1");
        }
    }
    // else we'll assume it's something to be done after lighting (eg. debug rendering)

    VulkanShaderCode* ret;

    FileSystem::PushCWD(FileSystem::GetAppDataPath()); // TODO: should only happen if path was forced, but that flag is long gone
    ret = VulkanShaderCode::Create(m_logicalDevice->GetDevice(), setup, engineDefines);
    FileSystem::PopCWD();

    return ret;
}

PipelineState* Device::CreatePipelineState(
    const ResourceName& resourceName,
    const ShaderCode* vertexCode,
	const ShaderCode* fragmentCode,
	const LightingConfig* overrideLightingConfig,
	const VertexLayout* vertexLayout,
	const Topology topology,
	const RasteriserStateSetup& rasterization,
	const DepthStencilStateSetup& depthStencil,
	const BlendStateSetup& blend)
{
	return new VulkanPipelineState(
		m_logicalDevice->GetDevice(),
        resourceName,
        m_globalPipelineLayout,
		m_renderPass,
		m_swapChain,
		(VulkanShaderCode*)vertexCode, (VulkanShaderCode*)fragmentCode, overrideLightingConfig,
        vertexLayout,
		topology,
		rasterization,
		depthStencil,
		blend);
}

void Device::SetPipelineState(PipelineState* pipelineState)
{
	VulkanPipelineState* devicePipelineState = (VulkanPipelineState*)pipelineState;
	VkPipeline vkPipeline = devicePipelineState->Get();

	m_currCommandBuffer->BindPipeline(vkPipeline);
	m_currPipeline = vkPipeline;
}
