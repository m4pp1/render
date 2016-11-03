#pragma once
#include "stdafx.h"
#include "Texture/TextureSampler.h"

enum TextureType
{
    TextureType_Diffuse,
    TextureType_Normal,
    TextureType_Specular,
    TextureType_Height,
    TextureType_Reflection,

    num_TextureType
};

struct TextureSetup
{
    TextureSetup()
        : m_textureType(num_TextureType)
        , m_isCubeMap(false)
        , m_uvSource(0)
    {
    }

    std::string             m_path;
    bool                    m_isCubeMap;
    TextureSamplerSetup     m_sampler;
    TextureType             m_textureType;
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
    std::vector<TextureSetup>   m_texture;

    DirectX::XMFLOAT4           m_ambientColour;

    bool                        m_hasDiffuseColour;
    DirectX::XMFLOAT4           m_diffuseColour;

    bool                        m_hasSpecularColour;
    DirectX::XMFLOAT4           m_specularColour; // .a = shininess

    bool                        m_isTwoSided;
    float                       m_reflectivity;
};
