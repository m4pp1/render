#pragma once
#include "stdafx.h"
#include "Texture/TextureSampler.h"
#include "State/RasteriserState.h"

struct TextureSetup
{
    TextureSetup()
        : m_isCubeMap(false)
        , m_uvSource(0)
    {
    }

    std::string             m_path;
    bool                    m_isCubeMap;
    TextureSamplerSetup     m_sampler;
    unsigned int            m_uvSource; // ie. 0=TEXCOORD0 etc
};

// this should be the bare minimum to setup the texture.
// everything else possible (eg. textures, constant buffer data) should be setup afterwards
struct MaterialSetup
{
    MaterialSetup()
        :   m_cullMode(CullMode_Back)
    {
    }

    std::string                 m_name;
    CullMode                    m_cullMode;
};
