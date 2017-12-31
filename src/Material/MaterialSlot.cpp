#include "stdafx.h"
#include "Material/MaterialSlot.h"
#include "Material/MaterialSetup.h"
#include "Texture/TextureManager.h"
#include "Device.h"

void MaterialSlotData::Init(const MaterialTextureSetup& setup)
{
    assert(m_texture == NULL); // no support for reassigning slots. could add Free() if necessary
    m_texture = TextureManager::Load(setup.m_filenames[0], setup.m_isCubeMap, setup.m_forceLinear, setup.m_forceWICLoader); // << FIXME: TextureManager should use TextureSetup
    m_sampler = Device::Get()->CreateTextureSampler(setup.m_sampler);
    m_uvChannel = setup.m_uvSource;
}

void MaterialSlotData::Free()
{
    if (m_texture)
    {
        TextureManager::Free(m_texture);
        assert(m_sampler);
        delete m_sampler;

        m_texture = NULL;
    }
}
