#pragma once
#include "stdafx.h"
#include "State/BlendState.h"
#include "DebugUtil/ResourceName.h"
#include <d3d11.h>

class DX11BlendState : public BlendState
{
public:
    ID3D11BlendState* m_blendState;

    ~DX11BlendState()
    {
        m_blendState->Release();
    }

    static DX11BlendState* Create(ID3D11Device* device, const ResourceName& resourceName, const BlendStateSetup& setup)
    {
        D3D11_BLEND_DESC desc;
        desc.AlphaToCoverageEnable = FALSE;
        desc.IndependentBlendEnable = FALSE;

        D3D11_RENDER_TARGET_BLEND_DESC& target = desc.RenderTarget[0];
        target.BlendEnable = FALSE;

        target.SrcBlend = D3D11_BLEND_ONE;
        target.DestBlend = D3D11_BLEND_ZERO;
        target.BlendOp = D3D11_BLEND_OP_ADD;

        target.SrcBlendAlpha = D3D11_BLEND_ONE;
        target.DestBlendAlpha = D3D11_BLEND_ZERO;
        target.BlendOpAlpha = D3D11_BLEND_OP_ADD;

        if (setup.AlphaBlend)
        {
            target.BlendEnable = TRUE;

            target.SrcBlend = D3D11_BLEND_SRC_ALPHA;
            target.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;

            target.SrcBlendAlpha = D3D11_BLEND_ZERO;
            target.DestBlendAlpha = D3D11_BLEND_ONE;
        }

        target.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;

        ID3D11BlendState* blendState;
        HRESULT hr = device->CreateBlendState(&desc, &blendState);
        assert(SUCCEEDED(hr));

        #ifdef DEBUG_USE_OBJECT_NAMES
        SetDebugObjectName(blendState, resourceName.m_text);
        #endif

        DX11BlendState* deviceBlendState = new DX11BlendState;
        deviceBlendState->m_blendState = blendState;
        return deviceBlendState;
    }
};