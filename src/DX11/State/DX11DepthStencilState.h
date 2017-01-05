#pragma once
#include "stdafx.h"
#include "State/DepthStencilState.h"
#include "DebugUtil/ResourceName.h"
#include "DX11/DX11Debug.h"
#include <d3d11.h>

class DX11DepthStencilState : public DepthStencilState
{
public:
    ID3D11DepthStencilState* m_state;

    ~DX11DepthStencilState()
    {
        m_state->Release();
    }

    static DX11DepthStencilState* Create(ID3D11Device* device, const ResourceName& resourceName, const DepthStencilStateSetup& setup)
    {
        // create the state
        D3D11_DEPTH_STENCIL_DESC dsDesc;

        dsDesc.DepthEnable = setup.m_depthTest ? TRUE : FALSE;
        dsDesc.DepthWriteMask = setup.m_depthWrite ? D3D11_DEPTH_WRITE_MASK_ALL : D3D11_DEPTH_WRITE_MASK_ZERO;
        dsDesc.DepthFunc = setup.m_depthTest ? D3D11_COMPARISON_LESS : D3D11_COMPARISON_ALWAYS;

        dsDesc.StencilEnable = FALSE;
        dsDesc.StencilReadMask = 0;
        dsDesc.StencilWriteMask = 0;

        dsDesc.FrontFace.StencilFailOp = D3D11_STENCIL_OP_KEEP;
        dsDesc.FrontFace.StencilDepthFailOp = D3D11_STENCIL_OP_KEEP;//D3D11_STENCIL_OP_INCR;
        dsDesc.FrontFace.StencilPassOp = D3D11_STENCIL_OP_REPLACE;
        dsDesc.FrontFace.StencilFunc = D3D11_COMPARISON_ALWAYS;

        dsDesc.BackFace.StencilFailOp = D3D11_STENCIL_OP_KEEP;
        dsDesc.BackFace.StencilDepthFailOp = D3D11_STENCIL_OP_KEEP;// D3D11_STENCIL_OP_DECR;
        dsDesc.BackFace.StencilPassOp = D3D11_STENCIL_OP_REPLACE;
        dsDesc.BackFace.StencilFunc = D3D11_COMPARISON_ALWAYS;

        if (setup.m_stencilWrite)
        {
            dsDesc.StencilEnable = TRUE;
            dsDesc.StencilWriteMask = 0xff;
        }
        else if (setup.m_stencilTest)
        {
            dsDesc.StencilEnable = TRUE;
            dsDesc.StencilReadMask = 0xff;
            dsDesc.FrontFace.StencilFunc = D3D11_COMPARISON_EQUAL;
            dsDesc.BackFace.StencilFunc = D3D11_COMPARISON_EQUAL;
            dsDesc.FrontFace.StencilPassOp = D3D11_STENCIL_OP_KEEP;
            dsDesc.BackFace.StencilPassOp = D3D11_STENCIL_OP_KEEP;
        }

        ID3D11DepthStencilState* state;
        HRESULT hr = device->CreateDepthStencilState(&dsDesc, &state);
        assert(SUCCEEDED(hr));

        #ifdef DEBUG_USE_OBJECT_NAMES
        SetDebugObjectName(state, resourceName.m_text);
        #endif

        DX11DepthStencilState* deviceState = new DX11DepthStencilState;
        deviceState->m_state = state;
        return deviceState;
    }
};