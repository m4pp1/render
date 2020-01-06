#pragma once
#include "RenderAPI/DX11/Derived/Texture/DX11Texture.h"

class DX11RenderTargetTexture : public DX11Texture
{
public:
    ID3D11RenderTargetView* m_renderTargetView;
    DXGI_FORMAT m_format;

    DX11RenderTargetTexture(const std::string& name, DXGI_FORMAT format, UINT width, UINT height, UINT depth, const Type type, const bool isBackBuffer)
        :   DX11Texture(name, width, height, depth, 1, type, isBackBuffer ? Flag_Present : Flag_None, isBackBuffer)
        ,   m_format(format)
    {

    }

protected:
    ~DX11RenderTargetTexture()
    {
        m_renderTargetView->Release();
    }

public:
    static DX11RenderTargetTexture* Create(
        ID3D11Device* device, 
        const std::string& name, 
        ID3D11Resource* resource,
        ID3D11ShaderResourceView* shaderResourceView, 
        ID3D11RenderTargetView* renderTargetView,
        const DXGI_FORMAT format,
        const UINT width, const UINT height, const UINT depth, const Type type, const bool isBackBuffer)
    {
        assert(shaderResourceView || isBackBuffer);
        assert(renderTargetView);

        DX11RenderTargetTexture* deviceTexture = new DX11RenderTargetTexture(name, format, width, height, depth, type, isBackBuffer);
        deviceTexture->m_resource = resource;
        deviceTexture->m_shaderResourceView = shaderResourceView;
        deviceTexture->m_renderTargetView = renderTargetView;
        return deviceTexture;
    }
};