/* 
 * beware: there's some irritating voodoo here relating to pipeline compatibility (layout compatibility), 
 * see various #reflectionnote search hits below
 */

#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanPipelineState.h"
#include "RenderAPI/Vulkan/Derived/VulkanVertexLayout.h"
#include "RenderAPI/Vulkan/Derived/VulkanShaderCode.h"
#include "RenderAPI/Vulkan/Derived/VulkanPass.h"
#include "RenderAPI/Vulkan/Abstractions/LogicalDevice.h"
#include "RenderAPI/Vulkan/Abstractions/SwapChain.h"
#include "RenderAPI/Vulkan/Abstractions/CommandBuffer.h"
#include "RenderAPI/Vulkan/Abstractions/DeferredDestroy.h"
#include "RenderAPI/Vulkan/Util/VulkanBindFinder.h"
#include "RenderAPI/Vulkan/Util/DescriptorPoolManager/Manager.h"
#include "RenderAPI/Vulkan/Util/DescriptorPoolManager/Options.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Device.h"
#include "System/Log.h"

// #reflectionnote
// - using an unoptimised version for reflection means we stand the best chance of 
//   getting the worst-case descriptor set (ie. with the most descriptors in)
// - defining this is the simplest option: always use the same unoptimised variant for all reflection,
//   this ensures all variants are identical. 
// - if this isn't defined it'll also compile an unoptimised version per-variant, 
//   which tends to be good enough, but wastes time.
//   i'm a bit worried about cases where per-variant defines differ enough where 
//   this define can't handle it
// - the main problem is VulkanMaterials creating descriptor sets 
//   with descriptor layouts which are incompatible with the pipeline layout
#define USE_REFLECTION_VARIANT_FOR_ALL_REFLECTION

std::vector<VulkanPipelineState*> VulkanPipelineState::s_allPipeline;
static const PipelineStateVariantStack::HashType InvalidHash = -1;

// TODO: something with resourceName
VulkanPipelineState::VulkanPipelineState(ResourceName resourceName, const PipelineStateSetup& pipelineStateSetup)
    : m_name(resourceName)
    , m_pipelineStateSetup(pipelineStateSetup)
{
    s_allPipeline.push_back(this);

    CreateReflectionVariant();
}

VulkanPipelineState::~VulkanPipelineState()
{
    std::vector<VulkanPipelineState*>::iterator iter = std::find(s_allPipeline.begin(), s_allPipeline.end(), this);
    assert(iter != s_allPipeline.end());
    s_allPipeline.erase(iter);

    DestroyPipeline(/*false*/);
}

// TODO: more static functions should have static prefix, it's ace!
// although vulkan spec states a VkPipeline only needs a VkRenderPass during construction (ie. it can be deleted after),
// the underlying RenderPass itself would have to remain the same (eg. if 'final pass' changes, the pipeline is no longer valid)
void VulkanPipelineState::StaticInvalidatePipelines()
{
    for (VulkanPipelineState* pipeline : s_allPipeline)
        pipeline->DestroyPipeline(/*true*/);
}

const VulkanPipelineStateVariantData* VulkanPipelineState::Get(VulkanPass* renderPass, const PipelineStateVariantStack& variantStack)
{
#ifdef DEBUG_USE_OBJECT_NAMES
    if (m_name.m_text == "assao-prepare-depths-pipe")
        m_name = m_name;
#endif

    /*const */PipelineStateVariantStack::HashType hash = variantStack.GetHash();
    hash ^= renderPass->GetCompatHash(); // bit clunky to hash this in at the last minute, but it's workable
    VariantHashToData::iterator iter = m_pipelineMap.find(hash);
    if (iter == m_pipelineMap.end())
    {
        VulkanPipelineStateVariantData data = Create(
            gVulkan.m_logicalDevice.GetDevice(),
            renderPass,
            &gVulkan.m_swapChain,
            m_pipelineStateSetup,
            variantStack.GetData(),
            hash);

        m_pipelineMap[hash] = data;

        return &m_pipelineMap[hash];
    }
    else
    {
        return &iter->second;
    }
}

void VulkanPipelineState::CreateReflectionVariant() const
{
    const size_t estimatedNumOutputs = m_pipelineStateSetup.m_perPassBlend.size(); // beware: will be 0 for several stock shaders
    assert(estimatedNumOutputs <= Vulkan::MaxOutputsPerDefaultRenderPass);
    VulkanPass* renderPass = gVulkan.m_defaultPass[estimatedNumOutputs];

    // #reflectionnote
    // our 'invalid' variant is unoptimsed, this should ensure no unused symbols are stripped - so we get full reflection data.
    // all other variants will have symbols stripped, but it's ok to set more, rather than less.
    // if a subsequent variant adds symbols through ifdefs, then we'd need to add something like a REFLECTION_PASS define
    PipelineStateVariantStack unoptStack;
    PipelineStateVariant unoptVariant;
    unoptVariant.m_unoptimised = true;
    unoptStack.Push(unoptVariant);

    VulkanPipelineStateVariantData data = Create(
        gVulkan.m_logicalDevice.GetDevice(),
        renderPass,
        &gVulkan.m_swapChain,
        m_pipelineStateSetup,
        unoptStack.GetData(),
        InvalidHash);

    // TODO: fixme
    // the stack variant we'll create has no concept of the number of outputs and our m_defaultPass is using one output
    // so anything with two outputs will reuse the default and break. let's try an invalid for now
    m_pipelineMap[InvalidHash] = data;
}

const VulkanPipelineStateVariantData* VulkanPipelineState::GetReflectionVariant() const
{
    VariantHashToData::const_iterator iter = m_pipelineMap.find(InvalidHash);
    if (iter == m_pipelineMap.end())
    {
        CreateReflectionVariant();
        iter = m_pipelineMap.find(InvalidHash);
    }
    return &iter->second; // idk why m_pipelineMap[InvalidHash] doesn't work
}

VulkanPipelineStateVariantData VulkanPipelineState::Create(
    VkDevice vkLogicalDevice,
    VulkanPass* renderPass,
    SwapChain* swapChain,
    const PipelineStateSetup& pipelineStateSetup,
    const PipelineStateVariant& variant,
    PipelineStateVariantStack::HashType variantHash) const
{
#ifdef DEBUG_USE_OBJECT_NAMES
    //if (m_name.m_text == "assao-prepare-depths-pipe")
    //    m_name.m_text = m_name.m_text;
#endif

    uint32_t numOutputs;
    VkRenderPass vkRenderPass = renderPass->Get(numOutputs);

    VulkanVertexLayout layout(pipelineStateSetup.m_vertLayoutSetup);
    
    VulkanPipelineStateVariantData variantData;
    #ifdef DEBUG_PIPELINE_VARIANT_KEEPS_SHADER_CODE_SETUP
    variantData.m_variantData = variant;
    #endif
    const bool optimise = !variant.m_unoptimised;

    const LightingConfig* lightingConfig = pipelineStateSetup.GetLightingConfig();
    std::shared_ptr<const ShaderCode> unoptimisedCode[num_ShaderType];
    for (int shaderType = 0; shaderType < num_ShaderType; ++shaderType)
    {
        ShaderCodeSetup setup = (shaderType == ShaderType_Vert) ? pipelineStateSetup.m_vertCodeSetup : pipelineStateSetup.m_fragCodeSetup;
        setup.AddDefines(variant.m_additionalDefines[shaderType]);

        #ifdef DEBUG_PIPELINE_VARIANT_KEEPS_SHADER_CODE_SETUP // set these after we've added the variant defines
        if (shaderType == ShaderType_Vert)
            variantData.m_vertSetup = setup;
        else if (shaderType == ShaderType_Frag)
            variantData.m_fragSetup = setup;
        #endif

        variantData.m_code[shaderType] = std::shared_ptr<ShaderCode>(Device::Get()->Compile(setup, lightingConfig, true, optimise));

        // #reflectionnote
        // we also always need to produce an unoptimised version, which we'll use to build a descriptor set layout and pipeline layout.
        // it's ok to have bindings in the layout which are not written, but it's not ok to write to bindings which have no definition in the descriptor set.
        // (ideally, they'd both actually match, but that means we need descriptor sets per variant)
        #ifdef USE_REFLECTION_VARIANT_FOR_ALL_REFLECTION
        if (variantHash != InvalidHash)
            unoptimisedCode[shaderType] = GetReflectionVariant()->m_code[shaderType];
        else
        #endif
            unoptimisedCode[shaderType] = std::shared_ptr<ShaderCode>(Device::Get()->Compile(setup, lightingConfig, true, false));
    }

    u32 layoutHash = PopulateVariantDataFromReflectedCode(variantData, unoptimisedCode, variantHash);

    // set up everything for the pipelineInfo
    std::vector<VkPipelineShaderStageCreateInfo> shaderStages;
    const VulkanShaderCode* vertCode = static_cast<const VulkanShaderCode*>(variantData.m_code[ShaderType_Vert].get());
    const VulkanShaderCode* fragCode = static_cast<const VulkanShaderCode*>(variantData.m_code[ShaderType_Frag].get());
    PopulateShaderStages(shaderStages, vkLogicalDevice,
        vertCode,
        fragCode);

    VkPipelineVertexInputStateCreateInfo vertexInputState = {};
    PopulateVertexInputState(vertexInputState, &layout);

    VkPipelineInputAssemblyStateCreateInfo inputAssembly = {};
    PopulateInputAssembly(inputAssembly, pipelineStateSetup.m_topology);

    VkPipelineViewportStateCreateInfo viewportState = {};
    PopulateViewportState(viewportState, swapChain);

    VkPipelineRasterizationStateCreateInfo rasterizationState = {};
    PopulateRasterizationState(rasterizationState, pipelineStateSetup.m_rasterisation, variant);

    VkPipelineMultisampleStateCreateInfo multisampleState = {};
    PopulateMultisampleState(multisampleState);

    VkPipelineColorBlendStateCreateInfo colourBlendState = {};
    PopulateColorBlend(colourBlendState, pipelineStateSetup.m_defaultBlend, pipelineStateSetup.m_perPassBlend, numOutputs);

    VkPipelineDepthStencilStateCreateInfo depthStencilState = {};
    PopulateDepthStencilState(depthStencilState, pipelineStateSetup.m_depthStencil, variant);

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

    // previously this used gVulkan.m_globalPipelineLayout.Get(), iirc largely to handle compiling shaders before we'd decided on outputs
    pipelineInfo.layout = variantData.m_pipelineLayout.Get();

    pipelineInfo.renderPass = vkRenderPass; // reference our pass
    pipelineInfo.subpass = 0; // sub-pass this will be used in

    pipelineInfo.basePipelineHandle = VK_NULL_HANDLE; // Optional (used for deriving new pipelines from existing ones)
    pipelineInfo.basePipelineIndex = -1; // Optional (alternate mechanism, by index)

#ifdef VK_REFLECTION
    {
        std::vector<SpvReflectInterfaceVariable*> inputAttributes;
        vertCode->GatherInputAttributes(inputAttributes);

        for (const VkVertexInputAttributeDescription& findAttr : layout.m_inputAttributeDescriptions)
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

                assertm(false, "%s: vertex layout contains data for %s%d which is not consumed by vertex shader", m_name.NameOrNull(), semanticName, semanticIndex);
            }
        }
    }
#endif

    VK_CHECK(vkCreateGraphicsPipelines(vkLogicalDevice, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &variantData.m_vkPipeline)); // second param is pipeline cache

    char pipelineName[512];
    sprintf_s(pipelineName, "%08x %s variant %08x Pipeline", layoutHash, m_name.NameOrNull(), variantHash);
    VulkanDebug::SetObjectName(VK_OBJECT_TYPE_PIPELINE, (uint64_t)variantData.m_vkPipeline, pipelineName);

#if 0 // should be redundant now, see comment by VulkanPipelineStateVariantData::m_owner
    Log("pipeline %08x (%s) created with renderpass %08x (%s)\n", variantData.m_vkPipeline, m_name.NameOrEmpty().c_str(), vkRenderPass, pipelineName);
#endif

    variantData.m_owner = this;
    variantData.m_refRenderPass = renderPass;

    return variantData;
}

void VulkanPipelineState::DestroyPipeline(/*const bool retainDefaultHash*/)
{
#if 0//def DEBUG_USE_OBJECT_NAMES
    Log("VulkanPipelineState::DestroyPipeline() %s\n", m_name.m_text.c_str());

    if (!strcmp(m_name.m_text.c_str(), "quadPipeline"))
        m_name = m_name;
#endif

#if 1
    for (const std::pair<PipelineStateVariantStack::HashType, VulkanPipelineStateVariantData>& pair : m_pipelineMap)
    {
        DeferredDestroy::Destroy(pair.second.m_vkPipeline);
        //DeferredDestroy::Destroy(pair.second.m_descriptorSetLayout.Get()); // TODO: some kind of refcounted release?
        DeferredDestroy::Destroy(pair.second.m_pipelineLayout.Get());
    }

    m_pipelineMap.clear();
#else
    // idk how good an idea this is, but we only ever create the default hash in the ctor,
    // so we don't want StaticInvalidatePipelines() to remove it.
    // alternatively we could just handle recreation in VulkanPipelineState::GetReflectionVariant()
    for(VariantHashToData::iterator iter = m_pipelineMap.begin(); iter != m_pipelineMap.end(); )
    {
        if (retainDefaultHash && iter->first == InvalidHash)
            ++iter;
        else
            iter = m_pipelineMap.erase(iter);
    }

    if (retainDefaultHash == false)
        assert(m_pipelineMap.size() == 0);
#endif
}

u32 VulkanPipelineState::PopulateVariantDataFromReflectedCode(
    VulkanPipelineStateVariantData& variantData,
    std::shared_ptr<const ShaderCode> unoptimisedCode[num_ShaderType],
    const PipelineStateVariantStack::HashType& variantHash) const
{
    static const VkShaderStageFlagBits stageToFlagBits[num_ShaderType] =
    {
        VK_SHADER_STAGE_VERTEX_BIT,
        VK_SHADER_STAGE_FRAGMENT_BIT
    };

#if 0
    const char* name = m_name.m_text.c_str(); // we should be forming multiple names
#else
    char name[512]; // temp name until we can get a hash
    sprintf_s(name, "PipelineLayout %s variant %08x", m_name.NameOrNull(), variantHash);
#endif

    LogicalDevice& logicalDevice = gVulkan.m_logicalDevice;
    VkDevice vkLogicalDevice = gVulkan.GetVkDevice();
    size_t numSwapIndex = gVulkan.m_swapChain.GetNum();

#ifdef FALLBACK_USE_LEGACY_LAYOUT
    // use the fixed descriptor set layout we have set up.
    // this variable will later be read in the VulkanMaterial causing us to use that fixed layout.
    //
    // note: iirc we still can't literally get away with using gVulkan.m_globalPipelineLayout
    // because the number of outputs can vary, but possibly there is more scope for reusing layouts.
    // i'm not too bothered as this is considered a legacy codepath
    u32 layoutHash = gVulkan.m_staticMaterialDescriptorSetLayoutHash;
    variantData.m_descriptorSetLayout = gVulkan.m_descriptorSetLayout[Vulkan::DescriptorSet_Material];
#else
    DescriptorSetLayout::Bindings dynamicLayoutBindings;

    for (int shaderType = 0; shaderType < num_ShaderType; ++shaderType)
    {
        //#reflectionnote
        #if 0 // reflect from optimised variant
        const VulkanShaderCode* code = static_cast<const VulkanShaderCode*>(variantData.m_code[shaderType].get()); 
        #else // reflect unoptimised variant
        const VulkanShaderCode* code = static_cast<const VulkanShaderCode*>(unoptimisedCode[shaderType].get()); 
        #endif

        const std::vector<VulkanShaderCode::Binding>& bindings = code->GetCachedBindings();
        VkShaderStageFlagBits stageBits = stageToFlagBits[shaderType];

        #if 1
        VulkanBindFinder shaderBindings;
        shaderBindings.Init(name, code, (ShaderType)shaderType);
        shaderBindings.DumpBindings(name, (ShaderType)shaderType, code);
        #endif

        std::vector<int> handledSamplers;
        for (const VulkanShaderCode::Binding& binding : bindings)
        {
            const uint32_t bindingIndex = binding.m_binding;

            // even when we disable features (see ENABLE_SKINNING), evidently bindings may exist in the reflected shader
            // ideally the macro would have made its way to the shader, but it's worth asserting here, 
            // rather than getting a "UNASSIGNED-CoreValidation-Shader-MissingDescriptor" validation error later
            assert(binding.m_set < logicalDevice.GetProperties().m_maxBoundDescriptorSets);

            if (binding.m_set != Vulkan::DescriptorSet_Material)
                continue;

            switch (binding.m_type)
            {
            case SPV_REFLECT_DESCRIPTOR_TYPE_UNIFORM_BUFFER:
                dynamicLayoutBindings.AddUniformBuffers(bindingIndex, 1, stageBits, false);
                break;
            case SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_BUFFER:
                dynamicLayoutBindings.AddStorageBuffers(bindingIndex, 1, stageBits, false);
                break;
            //case SPV_REFLECT_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER: // relies on EShTexSampTransUpgradeTextureRemoveSampler
            //    assert(binding.m_name); // glslang seems to null the same when it merges, so this is useless as we can't match it >_<
            //    dynamicLayoutBindings.AddCombinedImageSamplerLayouts(bindingIndex, 1, stageBits);
            //    break;
            case SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLED_IMAGE:
                {
                    bool foundMatchingSampler = false;
                    for (const VulkanShaderCode::Binding& otherBinding : bindings)
                        if (otherBinding.m_binding == binding.m_binding && otherBinding.m_type == SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLER)
                            foundMatchingSampler = true;

                    if (foundMatchingSampler)
                    {
                        dynamicLayoutBindings.AddCombinedImageSamplerLayouts(bindingIndex, 1, stageBits);
                        handledSamplers.push_back(binding.m_binding);
                    }
                    else
                        dynamicLayoutBindings.AddImage(bindingIndex, 1, stageBits);
                }
                break;
            case SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLER:
                if (std::find(handledSamplers.begin(), handledSamplers.end(), binding.m_binding) == handledSamplers.end())
                    dynamicLayoutBindings.AddSampler(bindingIndex, 1, stageBits);
                break;
            // case was added as a hack so assao reflected properly, but we don't need those assao paths so hacked shader & removing this code until we do
            //case SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_IMAGE:
            //    Log("TODO: handle SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_IMAGE properly\n");
            //    break;
            default:
                assert(0);
                break;
            }
        }
    }

    // build our DescriptorSetLayout for the material
    u32 layoutHash;
    variantData.m_descriptorSetLayout = gVulkan.m_descriptorPoolManager->CreateLayout(dynamicLayoutBindings, m_name, &layoutHash);
#endif

    const DescriptorSetLayout* dsl[Vulkan::num_DescriptorSet];

    for (int i = 0; i < Vulkan::num_DescriptorSet; i++)
        dsl[i] = (i == Vulkan::DescriptorSet_Material) ? variantData.m_descriptorSetLayout : gVulkan.m_descriptorSetLayout[i];

    variantData.m_pipelineLayout.Init(
        &logicalDevice,
        &dsl[0], Vulkan::num_DescriptorSet,
        Vulkan::PushConstantsStageMask, sizeof(Vulkan::PushConstants));

    char pipelineLayoutName[256];
    sprintf(pipelineLayoutName, "%08x %s variant %08x PipelineLayout", layoutHash, m_name.NameOrNull(), variantHash);
    VulkanDebug::SetObjectName(VK_OBJECT_TYPE_PIPELINE_LAYOUT, (uint64_t)variantData.m_pipelineLayout.Get(), pipelineLayoutName);

    return layoutHash;
}

void VulkanPipelineState::PopulateShaderStages(
    std::vector<VkPipelineShaderStageCreateInfo>& shaderStages,
    VkDevice vkLogicalDevice,
    const VulkanShaderCode* vertexCode,
    const VulkanShaderCode* fragmentCode) const
{
    VkPipelineShaderStageCreateInfo vertShaderStageInfo = {};
    vertShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    vertShaderStageInfo.stage = VK_SHADER_STAGE_VERTEX_BIT;
    vertShaderStageInfo.module = vertexCode->m_vkShaderModule;
    vertShaderStageInfo.pName = vertexCode->GetEntryPoint();

    VkPipelineShaderStageCreateInfo fragShaderStageInfo = {};
    fragShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    fragShaderStageInfo.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    fragShaderStageInfo.module = fragmentCode->m_vkShaderModule;
    fragShaderStageInfo.pName = fragmentCode->GetEntryPoint();

    shaderStages.push_back(vertShaderStageInfo);
    shaderStages.push_back(fragShaderStageInfo);
}

void VulkanPipelineState::PopulateVertexInputState(VkPipelineVertexInputStateCreateInfo& vertexInputState, const VulkanVertexLayout* vertexLayout) const
{
    VulkanVertexLayout* deviceVertexLayout = (VulkanVertexLayout*)vertexLayout;

    vertexInputState = deviceVertexLayout->m_createInfo;
}

void VulkanPipelineState::PopulateInputAssembly(VkPipelineInputAssemblyStateCreateInfo& inputAssembly, const DeviceTopology topology) const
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
    case DeviceTopology_LineList:
        inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_LINE_LIST;
        break;
    default:
        assertm(false, "topology not handled");
    }

    inputAssembly.primitiveRestartEnable = VK_FALSE; // for strips, if set to VK_TRUE, then can use -1 to separate strips
}

void VulkanPipelineState::PopulateViewportState(VkPipelineViewportStateCreateInfo& viewportState, SwapChain* swapChain) const
{
    // this will be dynamic, so just pass counts
    viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewportState.viewportCount = 1;
    viewportState.pViewports = nullptr;
    viewportState.scissorCount = 1;
    viewportState.pScissors = nullptr;
}

void VulkanPipelineState::PopulateRasterizationState(VkPipelineRasterizationStateCreateInfo& rasterizationState, const RasteriserStateSetup& rasterizationSetup, const PipelineStateVariant& variant) const
{
    rasterizationState.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterizationState.depthClampEnable = VK_FALSE; // set to VK_TRUE clamp, rather than clip fragments (weird. needs ? feature)
    rasterizationState.rasterizerDiscardEnable = VK_FALSE; // set to VK_TRUE to skip raterisation

    rasterizationState.polygonMode = (variant.m_forceWireframe || rasterizationSetup.m_wireframe) ? VK_POLYGON_MODE_LINE : VK_POLYGON_MODE_FILL; // for wireframe (needs wideLines)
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

void VulkanPipelineState::PopulateMultisampleState(VkPipelineMultisampleStateCreateInfo& multisampling) const
{
    multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisampling.sampleShadingEnable = VK_FALSE;
    multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    multisampling.minSampleShading = 1.0f; // Optional
    multisampling.pSampleMask = nullptr; // Optional
    multisampling.alphaToCoverageEnable = VK_FALSE; // Optional
    multisampling.alphaToOneEnable = VK_FALSE; // Optional
}

void VulkanPipelineState::PopulateColorBlend(VkPipelineColorBlendStateCreateInfo& colourBlending, const BlendStateSetup& defaultBlend, std::vector<BlendStateSetup> perPassBlend, const uint32_t numOutputs) const
{
    m_colorBlendAttachment.clear();

#if 0
    if (perPassBlend.size())
        assert(perPassBlend.size() == numOutputs); // tbh this isn't essential, was just a sanity check
#endif

    for (size_t i = 0; i < numOutputs; ++i)
    {
        VkPipelineColorBlendAttachmentState colorBlendAttachment = {};
        BlendStateSetup blend = perPassBlend.size() ? perPassBlend[i] : defaultBlend;

        colorBlendAttachment.colorWriteMask = /*VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT*/defaultBlend.m_writeMask;
        colorBlendAttachment.blendEnable = (blend.m_blendMode != BlendMode_None);

        switch (blend.m_blendMode)
        {
        case BlendMode_None:
            colorBlendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
            colorBlendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ZERO;
            colorBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
            colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            colorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
            colorBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;
            break;
        case BlendMode_Add:
            colorBlendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
            colorBlendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
            colorBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
            colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
            colorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            colorBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;
            break;
        case BlendMode_Subtract:
            colorBlendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
            colorBlendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
            colorBlendAttachment.colorBlendOp = VK_BLEND_OP_REVERSE_SUBTRACT;
            colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
            colorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            colorBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;
            break;
        case BlendMode_Alpha:
            colorBlendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
            colorBlendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            colorBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
            colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
            colorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            colorBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;
            break;
        case BlendMode_Multiply:
            colorBlendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_ZERO;
            colorBlendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_SRC_COLOR;
            colorBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
            colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
            colorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
            colorBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;
            break;
        default:
            assert(false);
            break;
        }

        m_colorBlendAttachment.push_back(colorBlendAttachment);
    }

    colourBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    colourBlending.logicOpEnable = VK_FALSE;
    colourBlending.logicOp = VK_LOGIC_OP_COPY; // Optional
    colourBlending.attachmentCount = (uint32_t)m_colorBlendAttachment.size();
    colourBlending.pAttachments = colourBlending.attachmentCount ? &m_colorBlendAttachment[0] : nullptr;
    colourBlending.blendConstants[0] = 1.0f; // Optional
    colourBlending.blendConstants[1] = 1.0f; // Optional
    colourBlending.blendConstants[2] = 1.0f; // Optional
    colourBlending.blendConstants[3] = 1.0f; // Optional
}

void VulkanPipelineState::PopulateDepthStencilState(VkPipelineDepthStencilStateCreateInfo& depthStencil, const DepthStencilStateSetup& depthStencilSetup, const PipelineStateVariant& variant) const
{
    depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    depthStencil.depthTestEnable = VK_TRUE;
    depthStencil.depthWriteEnable = depthStencilSetup.m_depthWrite ? VK_TRUE : VK_FALSE;
    depthStencil.depthCompareOp = depthStencilSetup.m_depthTest ? VK_COMPARE_OP_LESS_OR_EQUAL : VK_COMPARE_OP_ALWAYS;

    depthStencil.depthBoundsTestEnable = VK_FALSE;
    depthStencil.minDepthBounds = 0.0f; // Optional
    depthStencil.maxDepthBounds = 1.0f; // Optional

    depthStencil.stencilTestEnable = VK_FALSE;

    depthStencil.front.failOp = VK_STENCIL_OP_KEEP;
    depthStencil.front.depthFailOp = VK_STENCIL_OP_KEEP;//D3D11_STENCIL_OP_INCR;
    depthStencil.front.passOp = VK_STENCIL_OP_REPLACE;
    depthStencil.front.compareOp = VK_COMPARE_OP_ALWAYS;

    depthStencil.back.failOp = VK_STENCIL_OP_KEEP;
    depthStencil.back.depthFailOp = VK_STENCIL_OP_KEEP;// D3D11_STENCIL_OP_DECR;
    depthStencil.back.passOp = VK_STENCIL_OP_REPLACE; // you'd think this should be KEEP
    depthStencil.back.compareOp = VK_COMPARE_OP_ALWAYS;

    if (depthStencilSetup.m_stencilClear)
    {
        depthStencil.stencilTestEnable = VK_TRUE;
        depthStencil.front.reference = StencilMask_None;
        depthStencil.front.writeMask = StencilMask_All;
    }

    if (depthStencilSetup.m_stencilWrite || variant.m_setStencilWrite)
    {
        // skybox and unlit = 0x00, lit = 0x80
        // logic is (iirc): if ((stencilBufferValue & compareMask) == reference) stencilBufferValue |= (writeMask | reference);
        depthStencil.stencilTestEnable = VK_TRUE;       // dsDesc.StencilEnable = TRUE;
        // nb. compareOp from above is ALWAYS, so we don't need to set compareMask
        depthStencil.front.reference = StencilMask_All;
        depthStencil.front.writeMask = StencilMask_OpaqueGeometry;            // dsDesc.StencilWriteMask = 0x80;
        depthStencil.back = depthStencil.front; // needed for geometry rendered with CullMode_None
    }

    if (depthStencilSetup.m_stencilTest)
    {
        // start lighting: light pixels where ((S & 0x80) == 0x80)
        depthStencil.stencilTestEnable = VK_TRUE;              // dsDesc.StencilEnable = TRUE;
        depthStencil.front.compareMask = StencilMask_OpaqueGeometry;              // dsDesc.StencilReadMask = 0x80;
        depthStencil.front.reference = (depthStencilSetup.m_stencilTestFlipped ? 0 : StencilMask_OpaqueGeometry);
        depthStencil.front.compareOp = VK_COMPARE_OP_EQUAL; // dsDesc.FrontFace.StencilFunc = D3D11_COMPARISON_EQUAL;
        depthStencil.back.compareOp = VK_COMPARE_OP_EQUAL;  // dsDesc.BackFace.StencilFunc = D3D11_COMPARISON_EQUAL;
        depthStencil.front.passOp = VK_STENCIL_OP_KEEP;     // dsDesc.FrontFace.StencilPassOp = D3D11_STENCIL_OP_KEEP;
        depthStencil.back.passOp = VK_STENCIL_OP_KEEP;      // dsDesc.BackFace.StencilPassOp = D3D11_STENCIL_OP_KEEP;
        depthStencil.back = depthStencil.front; // needed for geometry rendered with CullMode_None
    }

    // http://kayru.org/articles/deferred-stencil/
    if (depthStencilSetup.m_lightPass1) // front faces
    {
        depthStencil.depthWriteEnable = VK_FALSE; // dsDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
        depthStencil.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL; // dsDesc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;

        depthStencil.stencilTestEnable = VK_TRUE;                       // dsDesc.StencilEnable = TRUE;
        depthStencil.front.compareMask = StencilMask_OpaqueGeometry;    // dsDesc.StencilReadMask = 0x80;  // set ref to 0x80
        depthStencil.front.writeMask = StencilMask_StencilLightTemp;    // dsDesc.StencilWriteMask = 0x40; // set for areas of the light volume that are not occluded by scene geometry
        depthStencil.front.reference = StencilMask_OpaqueGeometry | StencilMask_StencilLightTemp;
        depthStencil.front.compareOp = VK_COMPARE_OP_EQUAL;     // dsDesc.FrontFace.StencilFunc = D3D11_COMPARISON_EQUAL; // in practice, this doesn't matter currently as depth will never be greater as undrawn pixel are D=1
        depthStencil.front.passOp = VK_STENCIL_OP_KEEP;         // dsDesc.FrontFace.StencilPassOp = D3D11_STENCIL_OP_KEEP;
        depthStencil.front.depthFailOp = VK_STENCIL_OP_REPLACE; // dsDesc.FrontFace.StencilDepthFailOp = D3D11_STENCIL_OP_REPLACE;
    }

    if (depthStencilSetup.m_lightPass2) // back faces
    {
        depthStencil.depthWriteEnable = VK_FALSE; // dsDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
        depthStencil.depthCompareOp = VK_COMPARE_OP_GREATER_OR_EQUAL; // dsDesc.DepthFunc = D3D11_COMPARISON_GREATER_EQUAL;

        depthStencil.stencilTestEnable = VK_TRUE;               // dsDesc.StencilEnable = TRUE;
        depthStencil.back.compareMask = StencilMask_OpaqueGeometry | StencilMask_StencilLightTemp;  // dsDesc.StencilReadMask = 0x80 | 0x40; // set ref to 0x80 (ie. the bits where stencil wasn't changed)
        depthStencil.back.writeMask = StencilMask_StencilLightTemp;                                 // dsDesc.StencilWriteMask = 0x40;
        depthStencil.back.reference = StencilMask_OpaqueGeometry;
        depthStencil.back.compareOp = VK_COMPARE_OP_EQUAL;      // dsDesc.BackFace.StencilFunc = D3D11_COMPARISON_EQUAL;
        depthStencil.back.passOp = VK_STENCIL_OP_KEEP;          // dsDesc.BackFace.StencilPassOp = D3D11_STENCIL_OP_KEEP; // stencil wasn't set, so noop
        depthStencil.back.failOp = VK_STENCIL_OP_REPLACE;       // dsDesc.BackFace.StencilFailOp = D3D11_STENCIL_OP_REPLACE; // undo effects of previous pass
        depthStencil.back.depthFailOp = VK_STENCIL_OP_REPLACE;  // dsDesc.BackFace.StencilDepthFailOp = D3D11_STENCIL_OP_REPLACE;// undo effects of previous pass
    }
}

void VulkanPipelineState::PopulateDynamicState(std::vector<VkDynamicState>& dynamicState) const
{
    dynamicState.push_back(VK_DYNAMIC_STATE_VIEWPORT);
    dynamicState.push_back(VK_DYNAMIC_STATE_SCISSOR);
}
