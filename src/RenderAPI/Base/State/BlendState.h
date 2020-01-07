#pragma once
#include "stdafx.h"

enum BlendMode
{
    BlendMode_None,
    BlendMode_Add,
    BlendMode_Alpha,

    num_BlendMode
};

static const unsigned int WriteMask_None    = 0x0;
static const unsigned int WriteMask_All     = 0xf; // D3D11_COLOR_WRITE_ENABLE_ALL and 'all bits set in VkColorComponentFlagBits'

class BlendStateSetup
{
public:
    BlendStateSetup()
        : m_blendMode(BlendMode_None)
        , m_writeMask(WriteMask_All)
    {
    }

    BlendMode m_blendMode;
    unsigned char m_writeMask;
};

class BlendState
{
public:
    virtual ~BlendState() {}

protected:
    BlendState() {}
    BlendState(const BlendState&);
};
