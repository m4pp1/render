#pragma once
#include "stdafx.h"

// isn't used here, but it logically belongs here
// TODO: use it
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
        :   AlphaBlend(false)
        ,   AdditiveBlend(false)
        ,   WriteMask(0xf) // 0xf == D3D11_COLOR_WRITE_ENABLE_ALL
    {
    }

    bool AlphaBlend;
    bool AdditiveBlend;
    unsigned char WriteMask;
};

class BlendState
{
public:
    virtual ~BlendState() {}

protected:
    BlendState() {}
    BlendState(const BlendState&);
};
