#include "stdafx.h"
#include "Renderer/Pass/SceneRenderer/Shadow/ShadowPassConfig.h"
#include "Renderer/Pass/SceneRenderer/Shadow/ShadowCasterSceneRendererPass.h"

void ShadowPassConfig::ApplyToSubPassSetup(Pass::SubPassSetup& shadowReceiverSubPassSetup, PipelineStateVariant& variant)
{
    // explicitly adding a pass input will ensure the image has been transitioned properly by PassChain
    // note: no custom sampler, the one from ShadowSceneRendererPass is used
    const char* shadowMapName = m_pass->m_depthName;
    shadowReceiverSubPassSetup.AddFragDepthPassInput("g_shadowTexture", shadowMapName, true);

    variant.m_additionalDefines[ShaderType_Frag].push_back(ShaderDefine("USE_SHADOWS", "1"));
#ifdef CASCADING_SHADOW_MAPS
    variant.m_additionalDefines[ShaderType_Frag].push_back(ShaderDefine("CASCADING_SHADOW_MAPS", "1"));
#endif
}

const ShadowFameData::CascadeData* ShadowPassConfig::GetCascadeData(int lightIndex)
{
    const ShadowFameData* shadowData = &m_pass->m_shadowFrameData;

    if (shadowData->m_lightData.m_lightIndex == lightIndex)
        return shadowData->m_lightData.m_cascades;

    return nullptr;
}

const ShadowParams::HLSL* ShadowPassConfig::GetGlobals()
{
    return &m_pass->m_shadowParams.m_hlsl;
}

void ShadowPassConfig::BeginMainPass(Device* device)
{
    // TODO: something with the lights
    // similar to what we do with SetShadowData() above
    device->Shadow_SetCallback(this);
}

void ShadowPassConfig::EndMainPass(Device* device)
{
    device->Shadow_SetCallback(nullptr);
}
