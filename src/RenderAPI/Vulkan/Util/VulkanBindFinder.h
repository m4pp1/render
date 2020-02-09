#pragma once
#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanPipelineState.h"
#include "System/Log.h"

struct VulkanBindFinder
{
    void Init(const char* materialName, const VulkanPipelineStateVariantData* variantData, const ShaderType shaderType)
    {
        m_materialName = materialName;

        const VulkanShaderCode* code = static_cast<const VulkanShaderCode*>(variantData->m_code[shaderType].get());
        code->GatherBindings(m_bindings);

        #ifdef DEBUG_REFLECTION_DUMP
        Log("bindings dump for %s shaderType %d code %p\n", materialName, shaderType, code);
        for (const SpvReflectDescriptorBinding* binding : m_bindings)
            //if (binding->set == Vulkan::DescriptorSet_Material)
                Log("- %s %d.%d %s %s\n", shaderType == ShaderType_Vert ? "VP" : "FP", binding->set, binding->binding, binding->type_description->type_name, binding->name);
        #endif
    }

    uint32_t Find(const SpvReflectDescriptorType descriptorType, const char* name, const bool assertOnFail)
    {
        for (const SpvReflectDescriptorBinding* bind : m_bindings)
        {
            const char* bindingName;
            switch (bind->descriptor_type)
            {
            case SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLED_IMAGE:
            case SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLER:
                bindingName = bind->name;
                break;
            default:
                bindingName = bind->type_description->type_name;
                break;
            }

            if (bind->set == Vulkan::DescriptorSet_Material &&
                bind->descriptor_type == descriptorType &&
                !strcmp(bindingName, name))
            {
                return bind->binding;
            }
        }

        if (assertOnFail)
            assertm(false, "material %s failed to find binding %s, see m_bindings[] above", m_materialName, name);

        return -1;
    }

private:
    const char* m_materialName;
    std::vector<SpvReflectDescriptorBinding*> m_bindings;
};
