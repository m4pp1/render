#pragma once
#include "stdafx.h"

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
