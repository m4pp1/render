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
    ,   m_diffuseTexture(NULL)
    ,   m_diffuseSampler(NULL)
    ,   m_hasDiffuseColour(false)
    ,   m_hasSpecularColour(false)
{
    for(std::vector<TextureSetup>::const_iterator iter = setup.m_texture.begin(); iter != setup.m_texture.end(); ++iter)
    {
        const TextureSetup& textureSetup = *iter;

        m_diffuseTexture = TextureManager::Load(textureSetup.m_path);
        m_diffuseSampler = Device::Get()->CreateTextureSampler(textureSetup.m_sampler);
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
    if (m_diffuseTexture)
        TextureManager::Free(m_diffuseTexture);

    if (m_diffuseSampler)
        delete m_diffuseSampler;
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
