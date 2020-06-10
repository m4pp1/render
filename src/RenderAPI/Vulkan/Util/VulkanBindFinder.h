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
        m_bindings = &code->GetCachedBindings();

        #ifdef DEBUG_REFLECTION_DUMP
        Log("bindings dump for %s shaderType %d code %p\n", materialName, shaderType, code);
        for (const VulkanShaderCode::Binding& binding : *m_bindings)
            //if (binding->set == Vulkan::DescriptorSet_Material)
                Log("- %s %d.%d %s %s\n", shaderType == ShaderType_Vert ? "VP" : "FP", binding.m_set, binding.m_binding, binding.m_typeName, binding.m_name);
        #endif
    }

    uint32_t Find(const SpvReflectDescriptorType descriptorType, const char* name, const bool assertOnFail)
    {
        for (const VulkanShaderCode::Binding& bind : *m_bindings)
        {
            const char* bindingName;
            const SpvReflectDescriptorType bindType = (SpvReflectDescriptorType)bind.m_type; // dodgy, but enums match

            switch (bindType)
            {
            case SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLED_IMAGE:
            case SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLER:
                bindingName = bind.m_name;
                break;
            default:
                bindingName = bind.m_typeName;
                break;
            }

            if (bind.m_set == Vulkan::DescriptorSet_Material &&
                bindType == descriptorType &&
                !strcmp(bindingName, name))
            {
                return bind.m_binding;
            }
        }

        if (assertOnFail)
            assertm(false, "material %s failed to find binding %s, see m_bindings[] above", m_materialName, name);

        return -1;
    }

private:
    const char* m_materialName;
    const std::vector<VulkanShaderCode::Binding>* m_bindings;
};
