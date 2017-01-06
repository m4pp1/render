#pragma once
#include "stdafx.h"

// needs a bit more ;)
class BlendStateSetup
{
public:
    BlendStateSetup() : AlphaBlend(false), AdditiveBlend(false) {}

    bool AlphaBlend;
    bool AdditiveBlend;
};

class BlendState
{
public:
    virtual ~BlendState() {}

protected:
    BlendState() {}
    BlendState(const BlendState&);
};
