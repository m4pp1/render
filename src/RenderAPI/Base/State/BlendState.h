#pragma once
#include "stdafx.h"

enum BlendMode
{
    BlendMode_None,
    BlendMode_Add,
    BlendMode_Alpha,

    num_BlendMode
};

// needs a bit more ;)
class BlendStateSetup
{
public:
    BlendStateSetup()
        : m_blendMode(BlendMode_None)
        , m_writeMask(0xf) // 0xf == D3D11_COLOR_WRITE_ENABLE_ALL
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
