#pragma once
#include "stdafx.h"

static const int StencilMask_OpaqueGeometry     = 0x80; // we have written (lit) geometry here, unset pixels are cleared background or skybox (and therefore don't need lighting)
static const int StencilMask_StencilLightTemp   = 0x40; // temporary bit written during two pass stencil lighting
static const int StencilMask_None               = 0x00;
static const int StencilMask_All                = 0xff;

// currently only supports very restricted setups here, which match my current needs.
// - i mainly use a single stencil flag, which conveniently sidesteps needing a separate stencilRef value.
// - the lightpass are further custom setups for stencil lighting
// TODO: potentially we could even add helpers here and move some shared logic up from VulkanPipelineState and DX11DepthStencilState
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
