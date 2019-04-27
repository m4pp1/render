#include "stdafx.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/Texture/TextureSampler.h"
#include "RenderAPI/Base/State/RasteriserState.h"
#include "RenderAPI/Base/State/BlendState.h"
#include "RenderAPI/Base/Buffer/ConstantBuffer.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Device.h"

Material::Material(const MaterialSetup& setup)
    :   m_name(setup.m_name)
    ,   m_refCount(1)
    ,	m_sceneRenderPass(setup.m_sceneRenderPass)
{
    // note: we don't copy setup.m_defines here, we do it in the platform derived class
    // this is weird, but it means we can catch defines added during virtual MaterialSetup::TextureLoaded() callback
}

Material::~Material()
{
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

// Material::TextureSlot
void Material::TextureSlot::Init(const MaterialTextureSetup& setup)
{
    Texture* texture;

    if (setup.m_existingTexture)
    {
        texture = setup.m_existingTexture;
        TextureManager::AddRef(texture);
    }
    else
    {
        texture = TextureManager::Load(setup);
    }

    m_texture = texture;
    m_sampler = Device::Get()->CreateTextureSampler(setup.m_sampler, texture->GetMipLevels());
    m_uvChannel = setup.m_uvChannel;
}

void Material::TextureSlot::Done()
{
    if (m_texture)
    {
        TextureManager::Free(m_texture);
        m_texture = NULL;

        assert(m_sampler);
        delete m_sampler;
    }
}
