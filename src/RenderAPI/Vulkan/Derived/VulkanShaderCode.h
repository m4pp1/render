#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Vulkan/Abstractions/VulkanCommon.h"

class VulkanShaderCode : public ShaderCode
{
public:
    static VulkanShaderCode* Create(VkDevice vkLogicalDevice, const ShaderCodeSetup& shaderCodeSetup, const ShaderDefineVector& engineDefines);

    VulkanShaderCode(VkShaderModule vkShaderModule);
    ~VulkanShaderCode();

    VkShaderModule m_vkShaderModule;

private:
    static char* LoadFile(const char* name, size_t& size);

    static std::string DefineToLine(const ShaderDefine& define)
    {
        return std::string("#define ") + define.name + " " + define.definition + "\n";
    }

    static const char* ShaderDefineVectorToString(const ShaderDefineVector& shaderDefinesVector);
};
