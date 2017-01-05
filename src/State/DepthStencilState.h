#pragma once
#include "stdafx.h"

class DepthStencilStateSetup
{
public:
    DepthStencilStateSetup()
        : m_depthTest(true)
        , m_depthWrite(true)
        , m_stencilTest(false)
        , m_stencilWrite(false)
    {
    }

    bool m_depthTest, m_depthWrite;
    bool m_stencilTest, m_stencilWrite;
};

class DepthStencilState
{
public:
    virtual ~DepthStencilState() {}

protected:
    DepthStencilState() {}
    DepthStencilState(const DepthStencilState&);
};
