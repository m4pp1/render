#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Derived/VulkanShaderCode.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"
#include "System/FileSystem.h"

ShaderCode* Device::Compile(const ShaderCodeSetup& setup, LightingConfig* overrideLightingConfig, bool assertOnError)
{
    LightingConfig& lightingConfig = overrideLightingConfig ? *overrideLightingConfig : m_lightingConfig;
    ShaderDefineVector engineDefines;

    BuildEngineDefines(setup, lightingConfig, engineDefines);

    VulkanShaderCode* ret;

    FileSystem::PushCWD(FileSystem::GetAppDataPath()); // TODO: should only happen if path was forced, but that flag is long gone
    ret = VulkanShaderCode::Create(gVulkan.GetVkDevice(), setup, engineDefines);
    FileSystem::PopCWD();

    return ret;
}
