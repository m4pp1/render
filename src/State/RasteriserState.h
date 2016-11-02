#pragma once
#include "stdafx.h"

enum CullMode
{
    CullMode_Back,
    CullMode_Front,
    CullMode_None,
};

class RasteriserStateSetup
{
public:
    RasteriserStateSetup()
        :   m_cullMode(CullMode_Back)
    {
    }

    CullMode m_cullMode;
};

class RasteriserState
{
public:
    virtual ~RasteriserState() {}

protected:
    RasteriserState() {}
    RasteriserState(const RasteriserState&);
};
