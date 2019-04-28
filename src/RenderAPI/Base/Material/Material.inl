// this serves little purpose currently, but GetSceneRenderPass() needs thought
#pragma once
#include "RenderAPI/Base/Material/Material.h"
#include "Renderer/Scene/SceneRenderPass.h" // DEP_TODO: 
#include "RenderAPI/Device.h"

inline Texture* Material::GetTexture(ShaderType shaderType, const int materialSlotID)
{
    assert(shaderType < num_ShaderType);
    return m_materialSlots.m_slots[shaderType][materialSlotID].m_texture; // let std::vector handle the bounds test
}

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