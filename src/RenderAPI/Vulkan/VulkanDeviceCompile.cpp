#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Derived/VulkanShaderCode.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"

ShaderCode* Device::InternalCompile(const ShaderCodeSetup& setup, const ShaderDefineVector& engineDefines, bool assertOnError, bool optimise)
{
    return VulkanShaderCode::Create(gVulkan.m_logicalDevice, setup, engineDefines, optimise);
}
