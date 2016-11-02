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

        switch (textureSetup.m_textureType)
        {
        case TextureType_Diffuse:
            if (textureSetup.m_uvSource == 0)
            {
                m_diffuseTexture = TextureManager::Load(textureSetup.m_path);
                m_diffuseSampler = Device::Get()->CreateTextureSampler(textureSetup.m_sampler);
            }
            break;

        case TextureType_Normal:
            if (textureSetup.m_uvSource == 0)
            {
                m_normalTexture = TextureManager::Load(textureSetup.m_path);
                m_normalSampler = Device::Get()->CreateTextureSampler(textureSetup.m_sampler);
            }
            break;

        case TextureType_Height:
            if (textureSetup.m_uvSource == 0)
            {
                m_heightTexture = TextureManager::Load(textureSetup.m_path);
                m_heightSampler = Device::Get()->CreateTextureSampler(textureSetup.m_sampler);
                m_oneOverHeightMapW = 1.0f / m_heightTexture->GetWidth();
                m_oneOverHeightMapH = 1.0f / m_heightTexture->GetHeight();
            }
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
    if (m_diffuseTexture)
    {
        TextureManager::Free(m_diffuseTexture);
        assert(m_diffuseSampler);
        delete m_diffuseSampler;
    }

    if (m_normalTexture)
    {
        TextureManager::Free(m_normalTexture);
        assert(m_normalSampler);
        delete m_normalSampler;
    }

    if (m_heightTexture)
    {
        TextureManager::Free(m_heightTexture);
        assert(m_heightSampler);
        delete m_heightSampler;
    }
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
