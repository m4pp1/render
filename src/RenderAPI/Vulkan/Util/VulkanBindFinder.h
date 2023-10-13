#pragma once
#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanPipelineState.h"
#include "System/Log.h"

struct VulkanBindFinder
{
    void Init(const char* materialName, const VulkanPipelineStateVariantData* variantData, const ShaderType shaderType)
    {
        const ShaderCode* code = variantData->m_code[shaderType].get();
        const VulkanShaderCode* vulkanCode = static_cast<const VulkanShaderCode*>(code);

        Init(materialName, vulkanCode, shaderType);
    }

    void Init(const char* materialName, const VulkanShaderCode* vulkanCode, const ShaderType shaderType)
    {
        m_materialName = materialName;

        m_bindings = &vulkanCode->GetCachedBindings();

        #ifdef DEBUG_REFLECTION_DUMP // tbh DEBUG_DUMP_BINDINGS is quite similar to this but is in a less dependant file
        DumpBindings(maerialName, shaderType, code);
        #endif

    }


    uint32_t Find(const SpvReflectDescriptorType descriptorType, const char* name, const bool assertOnFail)
    {
        for (const VulkanShaderCode::Binding& bind : *m_bindings)
        {
            const char* bindingName = bind.m_name;
            const SpvReflectDescriptorType bindType = (SpvReflectDescriptorType)bind.m_type; // dodgy, but enums match

            if (bind.m_set == Vulkan::DescriptorSet_Material &&
                bindType == descriptorType &&
                !strcmp(bindingName, name))
            {
                return bind.m_binding;
            }
        }

        if (assertOnFail)
            assertm(false, "material %s failed to find requested binding %s in reflected shader code, see m_bindings[] above for shaders available bindings", m_materialName, name);

        return -1;
    }

    bool HasBinding(const SpvReflectDescriptorType descriptorType, uint32_t binding)
    {
        for (const VulkanShaderCode::Binding& bind : *m_bindings)
        {
            if (bind.m_binding == binding && (SpvReflectDescriptorType)bind.m_type == descriptorType) // see "dodgy" above
            {
                return true;
            }
        }

        return false;
    }

    void DumpBindings(const char* materialName, const ShaderType shaderType, const VulkanShaderCode* code)
    {
        Log("bindings dump for %s shaderType %d code %p\n", materialName, shaderType, code);
        for (const VulkanShaderCode::Binding& binding : *m_bindings)
            //if (binding->set == Vulkan::DescriptorSet_Material)
            Log("- %s %d.%d %s %s\n", shaderType == ShaderType_Vert ? "VP" : "FP", binding.m_set, binding.m_binding, binding.m_typeName, binding.m_name);
    }

private:
    const char* m_materialName;
    const std::vector<VulkanShaderCode::Binding>* m_bindings;
};
