#pragma once
#include "stdafx.h"
#include "State/RasteriserState.h"
#include "DebugUtil/ResourceName.h"
#include "DX11/DX11Debug.h"
#include <d3d11.h>

class DX11RasteriserState : public RasteriserState
{
public:
    ID3D11RasterizerState* m_state;

    ~DX11RasteriserState()
    {
        m_state->Release();
    }

    static DX11RasteriserState* Create(ID3D11Device* device, const ResourceName& resourceName, const RasteriserStateSetup& setup)
    {
        // nb. defaults taken from https://msdn.microsoft.com/en-us/library/windows/desktop/hh404489(v=vs.85).aspx
        D3D11_RASTERIZER_DESC desc;
        #if 1
        desc.FillMode = D3D11_FILL_SOLID;
        #else
        desc.FillMode = /*D3D11_FILL_SOLID*/D3D11_FILL_WIREFRAME;
        #endif
        switch (setup.m_cullMode)
        {
        case CullMode_Back:     desc.CullMode = D3D11_CULL_BACK; break;
        case CullMode_Front:    desc.CullMode = D3D11_CULL_FRONT; break;
        case CullMode_None:     desc.CullMode = D3D11_CULL_NONE; break;
        default:                assert(0);
        }
        desc.FrontCounterClockwise = FALSE;
        desc.DepthBias = 0;
        desc.SlopeScaledDepthBias = 0.0f;
        desc.DepthBiasClamp = 0.0f;
        desc.DepthClipEnable = TRUE;
        desc.ScissorEnable = FALSE;
        desc.MultisampleEnable = FALSE;
        desc.AntialiasedLineEnable = FALSE;

        ID3D11RasterizerState* state;
        HRESULT hr = device->CreateRasterizerState(&desc, &state); // nb. "If an application attempts to create a rasterizer-state interface with the same state as an existing interface, the same interface will be returned and the total number of unique rasterizer state objects will stay the same."
        assert(SUCCEEDED(hr));

        #ifdef DEBUG_USE_OBJECT_NAMES
        SetDebugObjectName(state, resourceName.m_text);
        #endif

        DX11RasteriserState* deviceState = new DX11RasteriserState;
        deviceState->m_state = state;
        return deviceState;
    }
};