#pragma once
#include "stdafx.h"

class TextureSamplerSetup
{
public:
    TextureSamplerSetup()
        : m_uAddressing(Addressing_Wrap)
        , m_vAddressing(Addressing_Wrap)
        , m_interpolate(true)
        , m_border(Border_OpaqueBlack)
    {
    }

    enum Addressing
    {
        Addressing_Wrap,
        Addressing_Clamp,
        Addressing_Mirror,
        Addressing_Border,

        num_Addressing
    };

    enum Border
    {
        Border_OpaqueBlack,
        Border_OpaqueWhite,

        num_Border
    };

    Addressing m_uAddressing;
    Addressing m_vAddressing;
    Border m_border;
    bool m_interpolate;
};

class TextureSampler
{
public:
    virtual ~TextureSampler() {}

protected:
    TextureSampler() {}
    TextureSampler(const TextureSampler&);
};