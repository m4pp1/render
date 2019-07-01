#include "stdafx.h"
//#include "RenderAPI/Base/Material/MaterialSlot.h"
//#include "RenderAPI/Base/Texture/Texture.h"
//#include "RenderAPI/Core/Manager/TextureManager.h"
//#include "RenderAPI/Device.h"
//
//void MaterialSlot::Init(const MaterialTextureSetup& setup)
//{
//    assert(setup.m_existingTexture);
//    m_texture = setup.m_existingTexture;
//
//    m_sampler = Device::Get()->CreateTextureSampler(setup.m_sampler, m_texture->GetMipLevels());
//    m_uvChannel = setup.m_uvChannel;
//
//    if (setup.m_dsReadOnly)
//        m_flags |= Flag_DepthStencilReadOnly;
//}
//
//void MaterialSlot::Done()
//{
//    if (m_texture)
//    {
//        TextureManager::Free(m_texture);
//        m_texture = NULL;
//
//        assert(m_sampler);
//        delete m_sampler;
//    }
//}
