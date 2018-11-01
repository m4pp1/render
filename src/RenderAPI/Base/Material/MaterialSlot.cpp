#include "stdafx.h"
#include "RenderAPI/Base/Material/MaterialSlot.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "Renderer/Texture/TextureManager.h" // DEP_TODO: 
#include "RenderAPI/Device.h"

/* LEGACY
void MaterialSlotData::Init(const MaterialTextureSetup& setup)
{
    assert(m_texture == NULL); // no support for reassigning slots. could add Free() if necessary
    int result;
    m_texture = TextureManager::Load(setup, &result);
    m_sampler = Device::Get()->CreateTextureSampler(setup.m_sampler);
    m_uvChannel = setup.m_uvSource;
    m_isX2Bias = (result & Device::LoadResult_IsX2Bias);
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
*/
