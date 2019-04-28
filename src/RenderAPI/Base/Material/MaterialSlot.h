#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"

// TODO: rename to MaterialSlot
struct TextureSlot
{
    TextureSlot()
        : m_texture(nullptr)
        , m_sampler(nullptr)
        , m_uvChannel(-1)
    {
    }

    void                        Init(const MaterialTextureSetup& setup);
    void                        Done();

    Texture*                    m_texture;
    TextureSampler*             m_sampler;
    unsigned int                m_uvChannel;                    // retained purely for PipelineState (for shader defines)
};

struct TextureSlots
{
    std::vector<TextureSlot>    m_slots[num_ShaderType];
};
