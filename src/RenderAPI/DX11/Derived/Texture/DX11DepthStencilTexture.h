#pragma once
#include "RenderAPI/DX11/Derived/Texture/DX11Texture.h"

class DX11DepthStencilTexture : public DX11Texture
{
public:
    ID3D11DepthStencilView*   m_depthStencilView;
    ID3D11DepthStencilView*   m_depthStencilViewReadOnly;
    ID3D11ShaderResourceView* m_stencilView;

    DX11DepthStencilTexture(const std::string& name, UINT width, UINT height, const Type type)
        :   DX11Texture(name, width, height, 1, 1, 1, type, Flag_None, false)
    {

    }

protected:
    ~DX11DepthStencilTexture()
    {
        m_depthStencilView->Release();
        m_depthStencilViewReadOnly->Release();
    }

public:
    static DX11DepthStencilTexture* Create(
        ID3D11Device* device,
        const std::string& name,
        ID3D11Resource* resource,
        ID3D11ShaderResourceView* shaderResourceView,
        ID3D11DepthStencilView* depthStencilView,
        ID3D11DepthStencilView* depthStencilViewReadOnly,
        ID3D11ShaderResourceView* stencilView,
        const UINT width, const UINT height, const Type type)
    {
        assert(shaderResourceView);
        assert(depthStencilView);

        DX11DepthStencilTexture* deviceTexture = new DX11DepthStencilTexture(name, width, height, type);
        deviceTexture->m_resource = resource;
        deviceTexture->m_shaderResourceView = shaderResourceView;
        deviceTexture->m_depthStencilView = depthStencilView;
        deviceTexture->m_depthStencilViewReadOnly = depthStencilViewReadOnly; // for use with OMSetRenderTargets() when we want to sample depth elsewhere
        deviceTexture->m_stencilView = stencilView;
        return deviceTexture;
    }
};