#include "stdafx.h"
#include "RenderAPI/DX11/Derived/Texture/DX11RenderTargetTexture.h"
#include "RenderAPI/DX11/DX11Globals.h"
#include "RenderAPI/DX11/DX11Debug.h"

// note: it's only possible for an RTV to target a single mip and array index
// so this is simpler than the SRV creation code
void DX11RenderTargetTexture::CreateTextureViewResource(const TextureViewData& data, ID3D11RenderTargetView** view)
{
    D3D11_RENDER_TARGET_VIEW_DESC rtViewDesc;
    rtViewDesc.Format = m_dxgiFormat;

    if (GetDepth() > 1)
    {
        rtViewDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE3D;
        rtViewDesc.Texture3D.MipSlice = data.m_mipIndex;
        rtViewDesc.Texture3D.FirstWSlice = 0;
        rtViewDesc.Texture3D.WSize = GetDepth();
    }
    else if (GetNumLayers() > 1)
    {
        rtViewDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2DARRAY;
        rtViewDesc.Texture2DArray.MipSlice = data.m_mipIndex;
        rtViewDesc.Texture2DArray.FirstArraySlice = data.m_layerIndex;
        rtViewDesc.Texture2DArray.ArraySize = 1;
    }
    else
    {
        rtViewDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
        rtViewDesc.Texture2D.MipSlice = data.m_mipIndex;
    }

    *view = nullptr;
    HRESULT hr = gDX11.m_device->CreateRenderTargetView(m_resource, &rtViewDesc, view);
    assert(SUCCEEDED(hr));
}

void DX11RenderTargetTexture::DestroyTextureViewResource(ID3D11RenderTargetView* view)
{
    view->Release();
}
