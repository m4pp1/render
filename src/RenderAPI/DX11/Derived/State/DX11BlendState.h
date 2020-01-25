#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/State/BlendStateSetup.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"
#include "RenderAPI/DX11/DX11Debug.h"
#include <d3d11.h>

class DX11BlendState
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

            target.BlendEnable = (setup.m_blendMode != BlendMode_None);

            target.BlendOp = (setup.m_blendMode == BlendMode_Subtract) ? D3D11_BLEND_OP_REV_SUBTRACT : D3D11_BLEND_OP_ADD;
            target.BlendOpAlpha = D3D11_BLEND_OP_ADD;

            switch (setup.m_blendMode)
            {
            case BlendMode_None:
                target.SrcBlend = D3D11_BLEND_ONE;
                target.DestBlend = D3D11_BLEND_ZERO;

                target.SrcBlendAlpha = D3D11_BLEND_ONE;
                target.DestBlendAlpha = D3D11_BLEND_ZERO;
                break;

            case BlendMode_Add:
            case BlendMode_Subtract:
                target.SrcBlend = D3D11_BLEND_ONE;
                target.DestBlend = D3D11_BLEND_ONE;

                target.SrcBlendAlpha = D3D11_BLEND_ZERO;
                target.DestBlendAlpha = D3D11_BLEND_ONE;
                break;

            case BlendMode_Alpha:
                target.SrcBlend = D3D11_BLEND_SRC_ALPHA;
                target.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;

                target.SrcBlendAlpha = D3D11_BLEND_ZERO;
                target.DestBlendAlpha = D3D11_BLEND_ONE;
                break;

            case BlendMode_Multiply:
                // bit weird, but this is how intel ssao does it
                // surely you could just have mul:(one,one)
                target.SrcBlend =  D3D11_BLEND_ZERO;
                target.DestBlend = D3D11_BLEND_SRC_COLOR;

                target.SrcBlendAlpha  = D3D11_BLEND_ZERO;
                target.DestBlendAlpha = D3D11_BLEND_SRC_ALPHA;
                break;
            }

            target.RenderTargetWriteMask = setup.m_writeMask;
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