#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"

//struct MaterialSlot
//{
//    MaterialSlot()
//        : m_texture(nullptr)
//        , m_sampler(nullptr)
//        , m_uvChannel(-1)
//        , m_flags(0)
//    {
//    }
//
//    void                        Init(const MaterialTextureSetup& setup);
//    void                        Done();
//
//    Texture*                    m_texture;
//    TextureSampler*             m_sampler;
//    unsigned int                m_uvChannel;                    // retained purely for PipelineState (for shader defines)
//    unsigned int                m_flags;
//
//    static const unsigned int   Flag_DepthStencilReadOnly = 0x01;
//};
//
//struct MaterialSlots
//{
//    std::vector<MaterialSlot>    m_slots[num_ShaderType];
//};
