#include "stdafx.h"
#include "Material/Material.h"
#include "Material/MaterialSetup.h"
#include "Texture/Texture.h"
#include "Texture/TextureSampler.h"
#include "Texture/TextureManager.h"
#include "Device.h"

Material::Material(const MaterialSetup& setup)
    :   m_name(setup.m_name)
    ,   m_refCount(1)
    ,   m_hasDiffuseColour(false)
    ,   m_hasSpecularColour(false)
{
    for(std::vector<TextureSetup>::const_iterator iter = setup.m_texture.begin(); iter != setup.m_texture.end(); ++iter)
    {
        const TextureSetup& textureSetup = *iter;

        switch (textureSetup.m_textureType)
        {
        case TextureType_Diffuse:
            m_diffuse.Init(textureSetup);
            break;

        case TextureType_Normal:
            m_normal.Init(textureSetup);
            break;

        case TextureType_Height:
            m_height.Init(textureSetup);
            m_oneOverHeightMapW = 1.0f / m_height.m_texture->GetWidth();
            m_oneOverHeightMapH = 1.0f / m_height.m_texture->GetHeight();
            break;
        }
    }

    if (setup.m_hasDiffuseColour)
    {
        m_hasDiffuseColour = true;
        m_diffuseColour = setup.m_diffuseColour;
    }

    if (setup.m_hasSpecularColour)
    {
        m_hasSpecularColour = true;
        m_specularColour = setup.m_specularColour;
    }
}

Material::~Material()
{
    m_diffuse.Free();
    m_normal.Free();
    m_height.Free();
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

void Material::Slot::Init(const TextureSetup& setup)
{
    assert(m_texture == NULL); // no support for reassigning slots. could add Free() if necessary
    m_texture = TextureManager::Load(setup.m_path);
    m_sampler = Device::Get()->CreateTextureSampler(setup.m_sampler);
    m_uvChannel = setup.m_uvSource;
}

void Material::Slot::Free()
{
    if (m_texture)
    {
        TextureManager::Free(m_texture);
        assert(m_sampler);
        delete m_sampler;

        m_texture = NULL;
    }
}
