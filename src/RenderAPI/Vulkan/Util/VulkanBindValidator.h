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
        std::vector<SpvReflectDescriptorBinding*> reflectedBindings;
        (static_cast<const VulkanShaderCode*>(shaderCode))->GatherBindings(reflectedBindings);

        for (auto reflectedBinding : reflectedBindings)
        {
            Binding binding(shaderType, reflectedBinding);
            m_allBindings.push_back(binding);
        }
    }

    void ValidateDescriptorSets(const char* materialName, const DescriptorSetChain** chains, const size_t numChains)
    {
        //if (!strcmp(materialName, "body_01_wa__triss.w2mesh#3"))
        //    materialName = materialName;

        for (Binding& binding : m_allBindings)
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
                    binding.m_shaderType == ShaderType_Vert ? "VERT" : "FRAG",
                    binding.m_set,
                    binding.m_binding,
                    binding.m_typeName,
                    binding.m_name,
                    binding.m_type);
        }
    }

    struct Binding
    {
        Binding(const ShaderType shaderType, const SpvReflectDescriptorBinding* reflectedBinding)
            : m_shaderType(shaderType)
        {
            m_name = reflectedBinding->name;
            m_typeName = reflectedBinding->type_description->type_name;
            m_type = (VkDescriptorType)reflectedBinding->descriptor_type;
            m_set = reflectedBinding->set;
            m_binding = reflectedBinding->binding;
        }

        ShaderType          m_shaderType;
        const char* m_name;
        const char* m_typeName;
        VkDescriptorType    m_type;
        uint32_t            m_set;
        uint32_t            m_binding;
    };

    std::vector<Binding> m_allBindings;
};
#endif

