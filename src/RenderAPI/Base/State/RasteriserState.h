#pragma once
#include "stdafx.h"

enum CullMode
{
    CullMode_Back,
    CullMode_Front,
    CullMode_None,

    num_CullMode
};

class RasteriserStateSetup
{
public:
    RasteriserStateSetup()
        :   m_cullMode(CullMode_Back)
        ,   m_wireframe(false)
    {
    }

    CullMode m_cullMode;
    bool m_wireframe;
};

class RasteriserState
{
public:
    virtual ~RasteriserState() {}

protected:
    RasteriserState() {}
    RasteriserState(const RasteriserState&);
};
