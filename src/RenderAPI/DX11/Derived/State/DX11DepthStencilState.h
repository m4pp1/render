#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/State/DepthStencilState.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"
#include "RenderAPI/DX11/DX11Debug.h"
#include <d3d11.h>

class DX11DepthStencilState : public DepthStencilState
{
public:
    ID3D11DepthStencilState* m_state;
    UINT m_refVal;

    ~DX11DepthStencilState()
    {
        m_state->Release();
    }

    static DX11DepthStencilState* Create(ID3D11Device* device, const ResourceName& resourceName, const DepthStencilStateSetup& setup)
    {
        // create the state
        D3D11_DEPTH_STENCIL_DESC dsDesc;
        UINT refVal = 0;

        dsDesc.DepthEnable = TRUE;
        dsDesc.DepthWriteMask = setup.m_depthWrite ? D3D11_DEPTH_WRITE_MASK_ALL : D3D11_DEPTH_WRITE_MASK_ZERO;
        dsDesc.DepthFunc = setup.m_depthTest ? D3D11_COMPARISON_LESS_EQUAL : D3D11_COMPARISON_ALWAYS; // was _LESS

        dsDesc.StencilEnable = FALSE;
        dsDesc.StencilReadMask = StencilMask_None;
        dsDesc.StencilWriteMask = StencilMask_None;

        dsDesc.FrontFace.StencilFailOp = D3D11_STENCIL_OP_KEEP;
        dsDesc.FrontFace.StencilDepthFailOp = D3D11_STENCIL_OP_KEEP;//D3D11_STENCIL_OP_INCR;
        dsDesc.FrontFace.StencilPassOp = D3D11_STENCIL_OP_REPLACE;
        dsDesc.FrontFace.StencilFunc = D3D11_COMPARISON_ALWAYS;

        dsDesc.BackFace.StencilFailOp = D3D11_STENCIL_OP_KEEP;
        dsDesc.BackFace.StencilDepthFailOp = D3D11_STENCIL_OP_KEEP;// D3D11_STENCIL_OP_DECR;
        dsDesc.BackFace.StencilPassOp = D3D11_STENCIL_OP_REPLACE;
        dsDesc.BackFace.StencilFunc = D3D11_COMPARISON_ALWAYS;

        if (setup.m_stencilClear)
        {
            dsDesc.StencilEnable = TRUE;
            dsDesc.StencilWriteMask = StencilMask_All;
            refVal = StencilMask_None;
        }
        else if (setup.m_stencilWrite)
        {
            dsDesc.StencilEnable = TRUE;
            dsDesc.StencilWriteMask = StencilMask_OpaqueGeometry;
            refVal = StencilMask_All; // from vk deductions
        }
        else if (setup.m_stencilTest)
        {
            dsDesc.StencilEnable = TRUE;
            dsDesc.StencilReadMask = StencilMask_OpaqueGeometry;
            dsDesc.FrontFace.StencilFunc = D3D11_COMPARISON_EQUAL;
            dsDesc.BackFace.StencilFunc = D3D11_COMPARISON_EQUAL;
            dsDesc.FrontFace.StencilPassOp = D3D11_STENCIL_OP_KEEP;
            dsDesc.BackFace.StencilPassOp = D3D11_STENCIL_OP_KEEP;
            refVal = (setup.m_stencilTestFlipped ? 0 : StencilMask_OpaqueGeometry); // from vk deductions
        }

        // http://kayru.org/articles/deferred-stencil/
        if (setup.m_lightPass1) // front faces
        {
            dsDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
            dsDesc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;

            dsDesc.StencilEnable = TRUE;
            dsDesc.StencilReadMask = StencilMask_OpaqueGeometry;  // set ref to 0x80
            dsDesc.StencilWriteMask = StencilMask_StencilLightTemp; // set for areas of the light volume that are not occluded by scene geometry
            dsDesc.FrontFace.StencilFunc = D3D11_COMPARISON_EQUAL; // in practice, this doesn't matter currently as depth will never be greater as undrawn pixel are D=1
            dsDesc.FrontFace.StencilPassOp = D3D11_STENCIL_OP_KEEP;
            dsDesc.FrontFace.StencilDepthFailOp = D3D11_STENCIL_OP_REPLACE;
            refVal = StencilMask_OpaqueGeometry | StencilMask_StencilLightTemp; // from vk deductions
        }

        if (setup.m_lightPass2) // back faces
        {
            dsDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
            dsDesc.DepthFunc = D3D11_COMPARISON_GREATER_EQUAL;

            dsDesc.StencilEnable = TRUE;
            dsDesc.StencilReadMask = StencilMask_OpaqueGeometry | StencilMask_StencilLightTemp; // set ref to 0x80 (ie. the bits where stencil wasn't changed)
            dsDesc.StencilWriteMask = StencilMask_StencilLightTemp;
            dsDesc.BackFace.StencilFunc = D3D11_COMPARISON_EQUAL;
            dsDesc.BackFace.StencilPassOp = D3D11_STENCIL_OP_KEEP; // stencil wasn't set, so noop
            dsDesc.BackFace.StencilFailOp = D3D11_STENCIL_OP_REPLACE; // undo effects of previous pass
            dsDesc.BackFace.StencilDepthFailOp = D3D11_STENCIL_OP_REPLACE;// undo effects of previous pass
            refVal = StencilMask_OpaqueGeometry; // from vk deductions
        }

        ID3D11DepthStencilState* state;
        HRESULT hr = device->CreateDepthStencilState(&dsDesc, &state);
        assert(SUCCEEDED(hr));

        #ifdef DEBUG_USE_OBJECT_NAMES
        SetDebugObjectName(state, resourceName.m_text);
        #endif

        DX11DepthStencilState* deviceState = new DX11DepthStencilState;
        deviceState->m_state = state;
        deviceState->m_refVal = refVal;
        return deviceState;
    }
};