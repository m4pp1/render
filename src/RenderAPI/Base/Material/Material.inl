#pragma once
#include "RenderAPI/Base/Material/Material.h"
#include "Renderer/Scene/SceneRenderPass.h" // DEP_TODO: 
#include "RenderAPI/Device.h"

inline Texture* Material::GetTexture(ShaderType shaderType, const int materialSlotID)
{
    assert(shaderType < num_ShaderType);
    return m_textureSlots[shaderType][materialSlotID].m_texture; // let std::vector handle the bounds test
}

/* LEGACY:
inline void Material::UpdateConstantBufferDataFromCache()
{
#ifdef VULKAN
    // VULKAN_TODO: fix this later
#else
    Device* device = Device::Get();

    assert(m_pixelConstantBufferCache.m_matSpecularColourShininess.w >= Device::s_specPowerRangeMin);
    assert(m_pixelConstantBufferCache.m_matSpecularColourShininess.w <= Device::s_specPowerRangeMax);

    {
        void* data = device->Map(m_vertexConstantBuffer);
        memcpy(data, &m_vertexConstantBufferCache, sizeof(m_vertexConstantBufferCache));
        device->Unmap(m_vertexConstantBuffer);
    }

    {
        void* data = device->Map(m_pixelConstantBuffer);
        memcpy(data, &m_pixelConstantBufferCache, sizeof(m_pixelConstantBufferCache));
        device->Unmap(m_pixelConstantBuffer);
    }
#endif
}*/

inline const SceneRenderPass Material::GetSceneRenderPass() const
{
/* LEGACY: although, we definitely want that, it just can't
    // force into transparent pass if blend state set to alpha
    if (m_blendState == Blend_Alpha)
        return SceneRenderPass_Transparent;

        return SceneRenderPass_Opaque;
*/
    return m_sceneRenderPass;
}