#pragma once
#include "stdafx.h"

class TextureSamplerSetup
{
public:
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