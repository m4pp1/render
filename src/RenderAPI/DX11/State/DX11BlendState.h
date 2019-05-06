#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/State/BlendState.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"
#include "RenderAPI/DX11/DX11Debug.h"
#include <d3d11.h>

class DX11BlendState : public BlendState
{
public:
    ID3D11BlendState* m_state;

    ~DX11BlendState()
    {
        m_state->Release();
    }

    static DX11BlendState* Create(ID3D11Device* device, const ResourceName& resourceName, const BlendStateSetup& defaultBlend, const std::vector<BlendStateSetup>& perPassBlend)
    {
        D3D11_BLEND_DESC desc;
        desc.AlphaToCoverageEnable = FALSE;
        desc.IndependentBlendEnable = FALSE;

        for (unsigned int pass = 0; pass < std::max(perPassBlend.size(), (size_t)1); ++pass)
        {
            BlendStateSetup setup = (pass < perPassBlend.size()) ? perPassBlend[pass] : defaultBlend;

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
            else if (setup.AdditiveBlend)
            {
                target.BlendEnable = TRUE;

                target.SrcBlend = D3D11_BLEND_ONE;
                target.DestBlend = D3D11_BLEND_ONE;

                target.SrcBlendAlpha = D3D11_BLEND_ZERO;
                target.DestBlendAlpha = D3D11_BLEND_ONE;
            }

            target.RenderTargetWriteMask = setup.WriteMask;
        }

        ID3D11BlendState* state;
        HRESULT hr = device->CreateBlendState(&desc, &state);
        assert(SUCCEEDED(hr));

        #ifdef DEBUG_USE_OBJECT_NAMES
        SetDebugObjectName(state, resourceName.m_text);
        #endif

        DX11BlendState* deviceState = new DX11BlendState;
        deviceState->m_state = state;
        return deviceState;
    }
};