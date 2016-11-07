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

void Material::SetMaterialSlotData(const MaterialSlotID slotID, const TextureSetup& textureSetup)
{
    assert(slotID < num_MaterialSlotID);

    MaterialSlotData* slotData = &m_materialSlotData[slotID];
    slotData->Init(textureSetup);

    switch (slotID)
    {
    case MaterialSlotID_Diffuse0:
    case MaterialSlotID_Normal0:
    case MaterialSlotID_Specular0:
        // no extra setup necessary
        break;

    case MaterialSlotID_Height0:
        m_oneOverHeightMapW = 1.0f / slotData->m_texture->GetWidth();
        m_oneOverHeightMapH = 1.0f / slotData->m_texture->GetHeight();
        break;

    case MaterialSlotID_Reflect0:
        assert(textureSetup.m_isCubeMap);
        break;

    default:
        assert(0);
        break;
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
