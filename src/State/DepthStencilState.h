#pragma once
#include "stdafx.h"

class DepthStencilStateSetup
{
public:
    DepthStencilStateSetup()
        : m_depthTest(true)
        , m_depthWrite(true)
    {
    }

    bool m_depthTest;
    bool m_depthWrite;
};

class DepthStencilState
{
public:
    virtual ~DepthStencilState() {}

protected:
    DepthStencilState() {}
    DepthStencilState(const DepthStencilState&);
};
