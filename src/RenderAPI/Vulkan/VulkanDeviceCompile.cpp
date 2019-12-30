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

    if (setup.HasDefine("LIGHTING"))
    {
#if 0 // these are now defined in DeferredSceneRenderPass
        // apply engine-wide defines
        #if defined(DEFERRED_LIGHTING)
        if (setup.HasDefine("PREVENT_DEFERRED_LIGHTING"))
            ; // workaround for ResourceParams::LoadFlags_ForceTransparent
        else
            AddShaderDefineToVector(engineDefines, "DEFERRED_LIGHTING", "1");
        #endif

        // these are now defined in DeferredSceneRenderPass
        //#if defined(DEFERRED_LIGHTING_DEBUG_POS_BUFFER)
        //AddShaderDefineToVector(engineDefines, "DEFERRED_LIGHTING_DEBUG_POS_BUFFER", "1");
        //#endif
#endif

        #ifdef DEFERRED_LIGHTING_FLOAT_NORMALS
        AddShaderDefineToVector(engineDefines, "DEFERRED_LIGHTING_FLOAT_NORMALS", "1");
        #endif

        for (unsigned int i = 0, mask = 1; i < lightingConfig.m_numLights; ++i, mask <<= 1)
        {
            std::string define;
            define.append("APPLY_LIGHT_");

            if (lightingConfig.m_lightFlagsPoint & mask)
                define.append("POS_");
            else
                define.append("DIR_");

            char index[2];
            index[0] = '0' + i;
            index[1] = 0;
            assert(index[0] <= '9');
            define.append(index);

            AddShaderDefineToVector(engineDefines, define, "1");
        }
    }
    // else we'll assume it's something to be done after lighting (eg. debug rendering)

    VulkanShaderCode* ret;

    FileSystem::PushCWD(FileSystem::GetAppDataPath()); // TODO: should only happen if path was forced, but that flag is long gone
    ret = VulkanShaderCode::Create(gVulkan.GetVkDevice(), setup, engineDefines);
    FileSystem::PopCWD();

    return ret;
}
