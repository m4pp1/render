#pragma once
#include "stdafx.h"

class TextureSamplerSetup
{
public:
    TextureSamplerSetup()
        : m_uAddressing(Addressing_Wrap)
        , m_vAddressing(Addressing_Wrap)
    {
    }

    enum Addressing
    {
        Addressing_Wrap,
        Addressing_Clamp,
        Addressing_Mirror,

        num_Addressing
    };

    Addressing m_uAddressing;
    Addressing m_vAddressing;
};

class TextureSampler
{
public:
    virtual ~TextureSampler() {}

protected:
    TextureSampler() {}
    TextureSampler(const TextureSampler&);
};