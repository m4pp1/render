#include "stdafx.h"
#include "RenderAPI/DX11/Derived/Texture/DX11DepthStencilTexture.h"
#include "RenderAPI/DX11/DX11Globals.h"
#include "RenderAPI/DX11/DX11Debug.h"

void DX11DepthStencilTexture::CreateTextureViewResource(const TextureViewData& data, Resources* view)
{
    HRESULT hr;

    uint32_t baseMip, numMips, baseLayer, numLayers;
    data.ParseToWildcard(baseMip, numMips, baseLayer, numLayers);

    // SRV
    {
        D3D11_SHADER_RESOURCE_VIEW_DESC srViewDesc;
        srViewDesc.Format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
        if (GetNumLayers() > 1)
        {
            srViewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
            srViewDesc.Texture2DArray.MipLevels = numMips;
            srViewDesc.Texture2DArray.MostDetailedMip = baseMip;
            srViewDesc.Texture2DArray.ArraySize = numLayers;
            srViewDesc.Texture2DArray.FirstArraySlice = baseLayer;
        }
        else
        {
            srViewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
            srViewDesc.Texture2D.MipLevels = numMips;
            srViewDesc.Texture2D.MostDetailedMip = baseMip;
        }

        // read only stencil
        srViewDesc.Format = DXGI_FORMAT_X24_TYPELESS_G8_UINT;
        hr = gDX11.m_device->CreateShaderResourceView(m_resource, &srViewDesc, &view->m_stencilView);
        assert(SUCCEEDED(hr));
    }

    // DSV
    {
        D3D11_DEPTH_STENCIL_VIEW_DESC dsViewDesc;
        dsViewDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
        if (GetNumLayers() > 1)
        {
            dsViewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2DARRAY;
            dsViewDesc.Texture2DArray.MipSlice = baseMip;
            dsViewDesc.Texture2DArray.ArraySize = numLayers;
            dsViewDesc.Texture2DArray.FirstArraySlice = baseLayer;
        }
        else
        {
            dsViewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
            dsViewDesc.Texture2D.MipSlice = baseMip;
        }
        dsViewDesc.Flags = 0;

        ID3D11DepthStencilView* dxDepthStencilView = NULL;
        hr = gDX11.m_device->CreateDepthStencilView(m_resource, &dsViewDesc, &view->m_depthStencilView);
        assert(SUCCEEDED(hr));

        // read only DSV (thanks MJP: https://www.gamedev.net/topic/589695-directx11-and-deferred-rendering/page-2#entry4747808)
        dsViewDesc.Flags = D3D11_DSV_READ_ONLY_DEPTH;
        ID3D11DepthStencilView* dxDepthStencilViewReadOnly = NULL;
        hr = gDX11.m_device->CreateDepthStencilView(m_resource, &dsViewDesc, &view->m_depthStencilViewReadOnly);
        assert(SUCCEEDED(hr));
    }
}

void DX11DepthStencilTexture::DestroyTextureViewResource(Resources& data)
{
    data.m_depthStencilView->Release();
    data.m_depthStencilViewReadOnly->Release();
    data.m_stencilView->Release();
}
