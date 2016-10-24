#pragma once
#include "stdafx.h"
#include "Texture/TextureSampler.h"

struct TextureSetup
{
    std::string             m_path;
    TextureSamplerSetup     m_sampler;
};

struct MaterialSetup
{
    MaterialSetup()
        :   m_hasDiffuseColour(false)
    {
    }

    std::string                 m_name;
    std::vector<TextureSetup>   m_texture;

    bool                        m_hasDiffuseColour;
    DirectX::XMFLOAT4           m_diffuseColour;

    bool                        m_hasSpecularColour;
    DirectX::XMFLOAT4           m_specularColour; // .a = shininess
};
