#pragma once
#include "stdafx.h"

class DepthStencilStateSetup
{
public:
    DepthStencilStateSetup()
        : m_depthTest(true)
        , m_depthWrite(true)
        , m_stencilClear(false)
        , m_stencilTest(false)
        , m_stencilTestFlipped(false)
        , m_stencilWrite(false)
        , m_lightPass1(false)
        , m_lightPass2(false)
    {
    }

    bool m_depthTest, m_depthWrite;
    bool m_stencilClear, m_stencilTest, m_stencilTestFlipped, m_stencilWrite;
    bool m_lightPass1, m_lightPass2;
};

class DepthStencilState
{
public:
    virtual ~DepthStencilState() {}

protected:
    DepthStencilState() {}
    DepthStencilState(const DepthStencilState&);
};
