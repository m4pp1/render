#pragma once
#include "stdafx.h"
#include "Texture/TextureSampler.h"
#include "State/RasteriserState.h"

struct TextureSetup
{
    TextureSetup()
        : m_isCubeMap(false)
        , m_forceLinear(false)
        , m_forceWICLoader(false)
        , m_uvSource(0)
    {
    }

    std::string             m_path;
    bool                    m_isCubeMap;
    bool                    m_forceLinear; // otherwise if USE_SRGB is defined, we will load as SRGB texture
    bool                    m_forceWICLoader;   // hack for witcher exporter, which exports as png files but with dds extension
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
