#pragma once
#include "stdafx.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Derived/VulkanShaderCode.h"
#include "RenderAPI/Vulkan/Derived/VulkanPipelineState.h"

#if defined(VK_REFLECTION) && defined(VK_DESCRIPTOR_SET_DEBUG_INFO)
// preferable to default vulkan error messages
#define VK_VALIDATE_BINDINGS
#endif

#ifdef VK_VALIDATE_BINDINGS
struct BindValidator
{
    BindValidator(const VulkanPipelineStateVariantData* currPipeline)
    {
        for (int shaderType = 0; shaderType < num_ShaderType; ++shaderType)
            AddPipelineBindings((ShaderType)shaderType, currPipeline->m_code[shaderType].get());
    }

    void AddPipelineBindings(const ShaderType shaderType, const ShaderCode* shaderCode)
    {
        const VulkanShaderCode* vulkanShaderCode = static_cast<const VulkanShaderCode*>(shaderCode);
        const std::vector<VulkanShaderCode::Binding>& bindings = vulkanShaderCode->GetCachedBindings();

        m_pipelineBindings[shaderType] = &bindings;
    }

    // check all the bindings specified in the pipeline (reflected from shader code)
    // can be satisfied by those supplied by the descriptor chains (generally coming from a material)
    void ValidateDescriptorSets(const char* materialName, const DescriptorSetChain** chains, const size_t numChains)
    {
        //if (!strcmp(materialName, "body_01_wa__triss.w2mesh#3"))
        //    materialName = materialName;

#if 1 // avoid stl or heap allocation, speeds up debug builds
        size_t numWrittenBindings = 0;
        for (uint32_t i = 0; i < numChains; ++i)
            numWrittenBindings += chains[i]->m_debugInfo.size();

        static const size_t MaxBindings = 256;
        assert(numWrittenBindings < MaxBindings);

        struct InfoAndSet
        {
            DescriptorSetChain::DebugInfo   m_info;
            uint32_t                        m_set;
        };

        InfoAndSet writtenBindings[MaxBindings];
        InfoAndSet* dst = writtenBindings;
        for (uint32_t i = 0; i < numChains; ++i)
        {
            const DescriptorSetChain* chain = chains[i];
            const uint32_t set = chain->m_setID;

            for (const DescriptorSetChain::DebugInfo& write : chain->m_debugInfo)
            {
                dst->m_info = write;
                dst->m_set = set;
                dst++;
            }
        }

        for (int shaderType = 0; shaderType < num_ShaderType; ++shaderType)
        {
            for (const VulkanShaderCode::Binding& pipelineBinding : *m_pipelineBindings[shaderType])
            {
                bool foundBinding = false;

                for (InfoAndSet* dst = writtenBindings; dst < writtenBindings + numWrittenBindings; ++dst)
                {
                    if (pipelineBinding.m_binding == dst->m_info.m_binding && pipelineBinding.m_set == dst->m_set)
                    {
                        switch (dst->m_info.m_type)
                        {
                        case VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER:
                        case VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC:
                            assert(pipelineBinding.m_type == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER);
                            break;
                        case VK_DESCRIPTOR_TYPE_STORAGE_BUFFER:
                        case VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC:
                            assert(pipelineBinding.m_type == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER);
                            break;
                        case VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER:
                            #if 1 // permit weird use case i've been relying on. works fine, but it's a bit weird
                            assert(pipelineBinding.m_type == VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE || pipelineBinding.m_type == VK_DESCRIPTOR_TYPE_SAMPLER);
                            #else
                            assert(pipelineBinding.m_type == VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER);
                            #endif
                            break;
                        case VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE:
                            assert(pipelineBinding.m_type == VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE);
                            break;
                        case VK_DESCRIPTOR_TYPE_SAMPLER:
                            assert(pipelineBinding.m_type == VK_DESCRIPTOR_TYPE_SAMPLER);
                            break;
                        default:
                            assert(0);
                        }

                        foundBinding = true;
                        break;
                    }
                }

                if (!foundBinding)
                {
                    bool foundSet = false;
                    for (const DescriptorSetChain** chain = chains; chain < chains + numChains; ++chain)
                        if ((*chain)->m_setID == pipelineBinding.m_set)
                            foundSet = true;

                    if (foundSet)
                    {
                        assertm(false, "material:%s %s set:%d binding:%d name:%s/%s type:%d did not have descriptor write",
                            materialName,
                            shaderType == ShaderType_Vert ? "VERT" : "FRAG",
                            pipelineBinding.m_set,
                            pipelineBinding.m_binding,
                            pipelineBinding.m_typeName,
                            pipelineBinding.m_name,
                            pipelineBinding.m_type);
                    }
                }
            }
        }
#else
        for (int shaderType = 0; shaderType < num_ShaderType; ++shaderType)
        {
            for (const VulkanShaderCode::Binding& binding : *m_pipelineBindings[shaderType])
            {
                bool foundSet = false;
                bool foundBinding = false;

                for (uint32_t i = 0; i < numChains; ++i)
                {
                    const DescriptorSetChain* chain = chains[i];
                    const uint32_t set = chain->m_setID;

                    if (binding.m_set == set)
                    {
                        foundSet = true;

                        for (const DescriptorSetChain::DebugInfo& write : chain->m_debugInfo)
                        {
                            if (binding.m_binding == write.m_binding)
                            {
                                switch (write.m_type)
                                {
                                case VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER:
                                case VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC:
                                    assert(binding.m_type == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER);
                                    break;
                                case VK_DESCRIPTOR_TYPE_STORAGE_BUFFER:
                                case VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC:
                                    assert(binding.m_type == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER);
                                    break;
                                case VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER:
                                    assert(binding.m_type == VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE || binding.m_type == VK_DESCRIPTOR_TYPE_SAMPLER);
                                    break;
                                case VK_DESCRIPTOR_TYPE_SAMPLER:
                                    assert(binding.m_type == VK_DESCRIPTOR_TYPE_SAMPLER);
                                    break;
                                default:
                                    assert(0);
                                }

                                foundBinding = true;
                                break;
                            }
                        }
                    }
                }

                if (foundSet)
                    assertm(foundBinding, "material:%s %s set:%d binding:%d name:%s/%s type:%d did not have descriptor write",
                        materialName,
                        shaderType == ShaderType_Vert ? "VERT" : "FRAG",
                        binding.m_set,
                        binding.m_binding,
                        binding.m_typeName,
                        binding.m_name,
                        binding.m_type);
            }
        }
#endif
    }

    const std::vector<VulkanShaderCode::Binding>* m_pipelineBindings[num_ShaderType];
};
#endif

