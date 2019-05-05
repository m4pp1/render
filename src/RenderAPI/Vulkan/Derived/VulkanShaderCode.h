#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Vulkan/Abstractions/VulkanCommon.h"
#include "contrib/SPIRV-Reflect/spirv_reflect.h"

#define VK_REFLECTION

class VulkanShaderCode : public ShaderCode
{
public:
    static VulkanShaderCode* Create(VkDevice vkLogicalDevice, const ShaderCodeSetup& shaderCodeSetup, const ShaderDefineVector& engineDefines);

    ~VulkanShaderCode();

    VkShaderModule m_vkShaderModule;

    #ifdef VK_REFLECTION
    void GatherBindings(std::vector<SpvReflectDescriptorBinding*>& bindings) const;

    void GatherInputAttributes(std::vector<SpvReflectInterfaceVariable*>& inputAttributes) const;
    #endif

protected:
    VulkanShaderCode(
        const ShaderCodeSetup& shaderCodeSetup,
        const VkShaderModule vkShaderModule
    #ifdef VK_REFLECTION
        , const SpvReflectShaderModule& reflection
    #endif
    );

private:
    static std::string DefineToLine(const ShaderDefine& define)
    {
        return std::string("#define ") + define.name + " " + define.definition + "\n";
    }

    static const char* ShaderDefineVectorToString(const ShaderDefineVector& shaderDefinesVector);

    #ifdef VK_REFLECTION
    SpvReflectShaderModule m_reflection;
    #endif
};
