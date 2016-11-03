#include "stdafx.h"
#include "Material/Material.h"
#include "Material/MaterialSetup.h"
#include "Texture/Texture.h"
#include "Texture/TextureSampler.h"
#include "State/RasteriserState.h"
#include "Device.h"

Material::Material(const MaterialSetup& setup)
    :   m_name(setup.m_name)
    ,   m_refCount(1)
    ,   m_ambientColour(setup.m_ambientColour)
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

        case TextureType_Specular:
            m_specular.Init(textureSetup);
            break;

        case TextureType_Height:
            m_height.Init(textureSetup);
            m_oneOverHeightMapW = 1.0f / m_height.m_texture->GetWidth();
            m_oneOverHeightMapH = 1.0f / m_height.m_texture->GetHeight();
            break;

        case TextureType_Reflection:
            assert(textureSetup.m_isCubeMap);
            m_reflect.Init(textureSetup);
            break;

        default:
            assert(0);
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

    m_reflectivity = setup.m_reflectivity;

    RasteriserStateSetup rasteriserStateSetup;
    rasteriserStateSetup.m_cullMode = setup.m_isTwoSided ? CullMode_None : CullMode_Back;
    m_rasteriserState = Device::Get()->CreateRasteriserState(ResourceName(setup.m_name), rasteriserStateSetup);
}

Material::~Material()
{
    delete m_rasteriserState;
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
