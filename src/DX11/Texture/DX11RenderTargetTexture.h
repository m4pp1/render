#pragma once
#include "DX11/Texture/DX11Texture.h"

class DX11RenderTargetTexture : public DX11Texture
{
public:
    ID3D11RenderTargetView* m_renderTargetView;

    DX11RenderTargetTexture(const std::string& name, UINT width, UINT height, const Type type, const bool isBackBuffer)
        :   DX11Texture(name, width, height, type, isBackBuffer)
    {

    }

    ~DX11RenderTargetTexture()
    {
        m_renderTargetView->Release();
    }

    static DX11RenderTargetTexture* Create(
        ID3D11Device* device, 
        const std::string& name, 
        ID3D11ShaderResourceView* shaderResourceView, 
        ID3D11RenderTargetView* renderTargetView,
        const UINT width, const UINT height, const Type type, const bool isBackBuffer)
    {
        assert(shaderResourceView || isBackBuffer);
        assert(renderTargetView);

        DX11RenderTargetTexture* deviceTexture = new DX11RenderTargetTexture(name, width, height, type, isBackBuffer);
        deviceTexture->m_shaderResourceView = shaderResourceView;
        deviceTexture->m_renderTargetView = renderTargetView;
        return deviceTexture;
    }
};