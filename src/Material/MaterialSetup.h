#pragma once
#include "stdafx.h"
#include "Texture/TextureSampler.h"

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

struct MaterialSetup
{
    MaterialSetup()
        :   m_hasDiffuseColour(false)
        ,   m_isTwoSided(false)
        ,   m_ambientColour(0.0f, 0.0f, 0.0f, 0.0f)
    {
    }

    std::string                 m_name;

    DirectX::XMFLOAT4           m_ambientColour;

    bool                        m_hasDiffuseColour;
    DirectX::XMFLOAT4           m_diffuseColour;

    bool                        m_hasSpecularColour;
    DirectX::XMFLOAT4           m_specularColour; // .a = shininess

    bool                        m_isTwoSided;
    float                       m_reflectivity;
};
