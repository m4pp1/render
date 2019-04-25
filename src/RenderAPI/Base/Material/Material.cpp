#include "stdafx.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/Texture/TextureSampler.h"
#include "RenderAPI/Base/State/RasteriserState.h"
#include "RenderAPI/Base/State/BlendState.h"
#include "RenderAPI/Base/Buffer/ConstantBuffer.h"
#include "RenderAPI/Device.h"

Material::Material(const MaterialSetup& setup)
    :   m_name(setup.m_name)
    ,   m_refCount(1)
    ,	m_sceneRenderPass(setup.m_sceneRenderPass)
{
}

Material::~Material()
{
}

// potentially we could move this code to the ctor if we can rearrange derived classes
void Material::SetTextures(MaterialSetup& materialSetup, const std::vector<ResolvedTexture>* resolvedShaderTextures)
{
    for (size_t shaderType = 0; shaderType < num_ShaderType; ++shaderType)
    {
        std::vector<TextureSlot>& textureSlots = m_textureSlots[shaderType];
        textureSlots.resize(resolvedShaderTextures[shaderType].size());

        for (const ResolvedTexture& resolvedTexture : resolvedShaderTextures[shaderType])
        {
            if (resolvedTexture.m_texture)
            {
                unsigned int slot = resolvedTexture.m_textureSetup->m_materialSlotID;

                materialSetup.TextureLoaded(
                    *resolvedTexture.m_textureSetup,
                    resolvedTexture.m_texture);

                textureSlots[slot].m_texture   = resolvedTexture.m_texture;
                textureSlots[slot].m_uvChannel = resolvedTexture.m_textureSetup->m_uvChannel;
            }
        }
    }
}

// this is a bit weird, as HasMaterialSlot() duplicates some of this
bool Material::GetUVChannelForMaterialSlotID(ShaderType shaderType, const int materialSlotID, unsigned int& uvChannel) const
{
    if (HasMaterialSlot(shaderType, materialSlotID))
    {
        uvChannel = m_textureSlots[shaderType][materialSlotID].m_uvChannel;
        return true;
    }

    return false;
}

// TODO: move to header so GetUVChannelForMaterialSlotID() can inline it?
bool Material::HasMaterialSlot(ShaderType shaderType, const int materialSlotID) const
{
    return (materialSlotID < m_textureSlots[shaderType].size() && m_textureSlots[shaderType][materialSlotID].m_uvChannel != -1);
}

void Material::AddRef()
{
    ++m_refCount;
}

ULONG Material::Release()
{
    assert(m_refCount);
    return --m_refCount;
}
